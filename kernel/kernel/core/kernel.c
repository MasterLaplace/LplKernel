#define __LPL_KERNEL__
#include <kernel/boot/boot_module.h>
#include <kernel/config.h>
#include <kernel/core/identity.h>
#include <kernel/cpu/stack_guard.h>

#include <kernel/acpi/initialization.h>
#include <kernel/acpi/tables.h>
#include <kernel/boot/helpers/multiboot_info_helper.h>
#include <kernel/boot/init_array.h>
#include <kernel/cpu/ap_bootstrap.h>
#include <kernel/cpu/ap_startup.h>
#include <kernel/cpu/ap_trampoline.h>
#include <kernel/cpu/apic_ipi.h>
#include <kernel/cpu/apic_timer.h>
#include <kernel/cpu/clock.h>
#include <kernel/cpu/cpu_topology.h>
#include <kernel/cpu/device_interrupt.h>
#include <kernel/cpu/helpers/acpi_helper.h>
#include <kernel/cpu/helpers/ap_startup_helper.h>
#include <kernel/cpu/helpers/apic_timer_helper.h>
#include <kernel/cpu/helpers/clock_helper.h>
#include <kernel/cpu/helpers/cpu_topology_helper.h>
#include <kernel/cpu/helpers/gdt_helper.h>
#include <kernel/cpu/helpers/ioapic_helper.h>
#include <kernel/cpu/helpers/pci_helper.h>
#include <kernel/cpu/idt.h>
#include <kernel/cpu/ioapic.h>
#include <kernel/cpu/irq.h>
#include <kernel/cpu/numa_policy.h>
#include <kernel/cpu/paging.h>
#include <kernel/cpu/pci.h>
#include <kernel/cpu/pic.h>
#include <kernel/cpu/pmm.h>
#include <kernel/drivers/framebuffer.h>
#include <kernel/drivers/helpers/keyboard_helper.h>
#include <kernel/drivers/keyboard.h>
#include <kernel/drivers/ps2_keyboard.h>
#include <kernel/drivers/ps2_mouse.h>
#include <kernel/hal/hal.h>
#include <kernel/memory/backpressure.h>
#include <kernel/memory/frame_arena.h>
#include <kernel/memory/heap.h>
#include <kernel/memory/helpers/core_allocators_helper.h>
#include <kernel/memory/helpers/heap_helper.h>
#include <kernel/memory/helpers/pmm_helper.h>
#include <kernel/memory/helpers/section_protection_helper.h>
#include <kernel/memory/pinned_memory.h>
#include <kernel/memory/pool_allocator.h>
#include <kernel/memory/ring_buffer.h>
#include <kernel/memory/section_protection.h>
#include <kernel/memory/slab.h>
#include <kernel/memory/stack_allocator.h>
#include <kernel/memory/tlsf.h>
#include <kernel/memory/vmm.h>
#include <kernel/power/energy_counter.h>
#include <kernel/power/processor_sleep.h>

#include <kernel/core/console.h>
#include <kernel/core/reconciler.h>
#include <kernel/core/smp.h>
#include <kernel/core/splash.h>
#include <kernel/diag/energy.h>
#include <kernel/diag/idle_states.h>
#include <kernel/diag/machine.h>
#include <kernel/diag/sysmon.h>
#include <kernel/diag/telemetry.h>
#include <kernel/dialogue/dialogue_channel.h>
#if defined(LPL_KERNEL_ENABLE_SMOKE_TESTS)
#    include <kernel/testing/test.h>
#endif

#if !defined(LPL_PLUGIN_UNAVAILABLE)
#    include <libengine/libengine.h>
#endif
#if !defined(LPL_ASSISTANT_UNAVAILABLE)
#    include <libassistant/libassistant.h>
#endif
#if !defined(LPL_KNOWLEDGE_UNAVAILABLE)
#    include <libknowledge/libknowledge.h>
#endif

#define KERNEL_FRAME_ARENA_DEFAULT_CAPACITY_BYTES     16384u
#define KERNEL_STACK_ALLOCATOR_DEFAULT_CAPACITY_BYTES 16384u
#define KERNEL_POOL_ALLOCATOR_DEFAULT_OBJECT_SIZE     64u
#define KERNEL_POOL_ALLOCATOR_DEFAULT_OBJECT_COUNT    128u
#define KERNEL_RING_BUFFER_DEFAULT_SLOT_SIZE          32u
#define KERNEL_RING_BUFFER_DEFAULT_SLOT_COUNT         256u

static const char WELCOME_MESSAGE[] = ""
                                      "/==+--  _                                         ---+\n"
                                      "| \\|   | |                  _                        |\n"
                                      "+  |   | |     __ _  ____  | |    __ _  ____  ___    |\n"
                                      "   |   | |    / _` ||  _ \\ | |   / _` |/ ___\\/ _ \\   |\n"
                                      "   |   | |___| (_| || |_| || |__| (_| | (___|  __/   |\\\n"
                                      "   |   \\_____|\\__,_|| ___/ \\____|\\__,_|\\____/\\___|   ||\n"
                                      "   |                | |_                             | \\\n"
                                      "   +---             |___|                          --+==+\n\n";

extern MultibootInfo_t *multiboot_info;

GlobalDescriptorTable_t global_descriptor_table = {0};
InterruptDescriptorTable_t interrupt_descriptor_table = {0};
static TaskStateSegment_t task_state_segment = {0};
Serial_t com1;

/**
 * @brief The interrupt model the boot tells firmware (ACPI specification, §3.8 step 5): the APIC model when the MADT
 *        declares an I/O APIC and a device interrupt reaches a core in the mode the local APICs will run
 *        (device_interrupt_platform_delivers), the I/O APIC then taking the PCI interrupts a device without MSI
 *        raises; the PIC model otherwise, which keeps them on the 8259.
 */
static uint8_t kernel_interrupt_model(void)
{
    return (advanced_configuration_and_power_interface_madt_is_available() &&
            advanced_configuration_and_power_interface_madt_get_io_apic_count() != 0u &&
            device_interrupt_platform_delivers()) ?
               ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_INTERRUPT_MODEL_APIC :
               ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_INTERRUPT_MODEL_PIC;
}

/**
 * @brief Whether the local timer is calibrated, so that it can take the tick from the PIT.
 *
 * @details It is in every profile, unless the boot line holds CLOCK_KEEP_THE_PIT_OPTION: the kernel
 *          then takes the path of a failed calibration, and the PIT keeps the tick.
 *
 * @return 1 when the local timer is to be calibrated, 0 when the boot line declines it.
 */
static uint8_t kernel_policy_calibrate_apic_timer(void)
{
    return boot_command_line_holds(CLOCK_KEEP_THE_PIT_OPTION) ? 0u : 1u;
}

static uint8_t kernel_policy_enable_ioapic_keyboard_owner(void)
{
#if defined(LPL_KERNEL_REAL_TIME_MODE)
    return 1u;
#else
    return 0u;
#endif
}

/**
 * @brief Declare every bounded queue in the kernel, and what a loss on it costs.
 *
 * Here rather than in each driver, because the value of the registry is that ONE
 * place answers "what can drop, and does it matter" — a driver registering itself
 * would put the answer back where nobody looks. Capacities are read from the queues
 * themselves so no number is written down twice.
 *
 * @details What a loss costs, queue by queue:
 *          - `keyboard_scancode`: a missed scan code is a missed keystroke and nothing more;
 *          - `mouse_byte`: a missed byte desynchronises a packet, which the driver already
 *            detects and resynchronises on — so the loss is bounded to one movement;
 *          - `dialogue_byte`: a byte lost from the middle of a sentence does not cost a byte,
 *            it costs the sentence, since the consumer reads what remains and cannot tell it
 *            is incomplete. The only queue where a drop corrupts;
 *          - `kernel_ring`: the general-purpose ring carries whole records, so a refused
 *            enqueue loses one record and leaves the others intact. Its counter is also raised
 *            on purpose by the ring buffer's test, which is exactly why it must not be
 *            counted as corrupting.
 */
static void kernel_register_bounded_queues(void)
{
    kernel_backpressure_reset();

    kernel_backpressure_register("keyboard_scancode", KERNEL_BACKPRESSURE_POLICY_DROP_TOLERATED,
                                 keyboard_get_ring_capacity(), keyboard_get_dropped_char_count);
    kernel_backpressure_register("mouse_byte", KERNEL_BACKPRESSURE_POLICY_DROP_TOLERATED,
                                 personal_system_2_mouse_get_ring_capacity(),
                                 personal_system_2_mouse_get_dropped_byte_count);
    kernel_backpressure_register("dialogue_byte", KERNEL_BACKPRESSURE_POLICY_DROP_CORRUPTS,
                                 KERNEL_DIALOGUE_CHANNEL_CAPACITY, kernel_dialogue_channel_dropped);
    kernel_backpressure_register("kernel_ring", KERNEL_BACKPRESSURE_POLICY_DROP_TOLERATED,
                                 kernel_ring_buffer_get_capacity(), kernel_ring_buffer_get_failed_enqueue_count);
}

/**
 * @brief State what this kernel commits to, so something can keep checking it.
 *
 * @note Declared after the section protection pass, so the page count it commits to is the
 *       one that was actually established rather than the one that was intended.
 */
static void kernel_declare_reconciler_contract(void)
{
    const KernelReconcilerDeclaration_t declaration = {
        .frame_arena_capacity_bytes = KERNEL_FRAME_ARENA_DEFAULT_CAPACITY_BYTES,
        .real_time_violation_budget = 0u,
        .read_only_page_count = kernel_section_protection_get_read_only_page_count(),
        .duty_cycle_ceiling_permille = KERNEL_RECONCILER_DUTY_CYCLE_CEILING_PERMILLE,
        .require_section_protection = true,
        .require_write_protect = true,
        .bound_duty_cycle = true,
    };

    kernel_reconciler_declare(&declaration);
}

/**
 * @brief Makes code, constants and the constructor tables read-only, and reports the result.
 *
 * @note Called from kernel_main and not from kernel_initialize: the constructor tables sit
 *       inside the protected range, and kernel_initialize is itself a global constructor —
 *       protecting from there would depend on being the last one to run. By kernel_main
 *       every constructor has completed and nothing writes to code, constants or those tables
 *       again.
 */
static void kernel_protect_read_only_sections(void)
{
    write_section_protection_info(&com1, kernel_section_protection_apply());
}

/**
 * @brief Reports what the live checks saw over the boot.
 *
 * @note Called after the tests rather than before: by then the periodic tick has driven
 *       reconciler passes of its own, so `passes` exceeding what the reconciler's test drove
 *       by hand is what shows the live check is running and not merely wired. The published
 *       stage of the tests runs after it and checks what these records say.
 */
static void kernel_report_live_checks(void)
{
    kernel_symmetric_multiprocessing_report(&com1);
    kernel_reconciler_report(&com1);
    kernel_telemetry_report(&com1);
}

/**
 * @brief Says on COM1 that the boot line was cut, and how much of it the kernel kept: the options
 *        past the cut, a test selection among them, are lost.
 */
static void kernel_report_cut_boot_line(void)
{
    const uint32_t dropped = boot_command_line_dropped();
    const uint32_t kept = BOOT_COMMAND_LINE_CAPACITY - 1u;

    if (dropped == 0u)
        return;
    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: WARNING: the boot line holds ");
    serial_write_unsigned(&com1, kept + dropped);
    serial_write_string(&com1, " characters and the kernel keeps ");
    serial_write_unsigned(&com1, kept);
    serial_write_string(&com1, ": the options past them are lost\n");
}

/**
 * @brief Brings the virtio-gpu scanout up when there is one, and proves it is alive.
 *
 * @details A live display is cleared to a recognisable colour and presented through the GPU,
 *          so a working scanout is visible as well as reported.
 */
static void kernel_bring_up_virtio_display(void)
{
    if (!hardware_abstraction_layer_virtio_gpu_display_init())
    {
        if (hardware_abstraction_layer_virtio_gpu_display_window_out_of_reach())
            serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING
                                       "]: virtio-gpu display: register window above 4 GiB, out of reach "
                                       "(software-LFB only)\n");
        else
            serial_write_string(&com1,
                                "[" KERNEL_SYSTEM_STRING "]: virtio-gpu display: unavailable (software-LFB only)\n");
        return;
    }

    hardware_abstraction_layer_surface_descriptor_t surface;
    (void) hardware_abstraction_layer_virtio_gpu_display_query(&surface);
    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: virtio-gpu display active: ");
    serial_write_hex32(&com1, surface.width);
    serial_write_string(&com1, "x");
    serial_write_hex32(&com1, surface.height);
    serial_write_string(&com1, "\n");

    hardware_abstraction_layer_display_clear(0x00102040u);
    hardware_abstraction_layer_display_present();
}

/**
 * @brief Main kernel initialization function, called as a constructor before main().
 *
 * Initialization sequence:
 * - Initialize serial port for early debug output.
 * - Print welcome message and Multiboot info for debugging.
 * - Initialize the Global Descriptor Table (GDT) and load it into the CPU.
 * - Initialize the Interrupt Descriptor Table (IDT) and load it into the CPU.
 * - Initialize the system clock and print its info.
 * - Initialize CPU topology and print its info.
 * - Initialize runtime paging and the kernel virtual memory manager (VMM).
 * - Initialize the Physical Memory Manager (PMM) and print initial info.
 * - Initialize ACPI MADT and NUMA policy, then print their info.
 * - Extend PMM mapping to cover all available physical memory and print info.
 * - Initialize the kernel heap and print its info.
 * - Initialize core allocators (frame arena, stack allocator, pool allocator, pinned memory) and print their info.
 * - Initialize the kernel ring buffer and print its info.
 * - Initialize the APIC timer if the policy allows, then print its state.
 * - Start discovered Application Processors (APs) and print their state.
 * - Initialize the IOAPIC keyboard route if the policy allows, then print its state.
 * - Run the tests of the initialization stage.
 */
__attribute__((constructor)) void kernel_initialize(void)
{
    serial_initialize(&com1, COM1, 9600);
    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: serial port initialisation successful.\n");
    serial_write_string(&com1, kernel_identity_telemetry());
#if !defined(LPL_PLUGIN_UNAVAILABLE)
    serial_write_string(&com1, libengine_identity_telemetry());
#endif
#if !defined(LPL_ASSISTANT_UNAVAILABLE)
    serial_write_string(&com1, libassistant_identity_telemetry());
#endif
#if !defined(LPL_KNOWLEDGE_UNAVAILABLE)
    serial_write_string(&com1, libknowledge_identity_telemetry());
#endif

    terminal_initialize();

    kernel_splash_initialize(17);
    kernel_splash_update("Initializing Serial COM1 (9600 baud)");

    if (!multiboot_info)
    {
        serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "] ERROR: Multiboot info is NULL in constructor!\n");
        return;
    }

    write_multiboot_info(&com1, KERNEL_VIRTUAL_BASE, multiboot_info);
    boot_command_line_capture();
    kernel_report_cut_boot_line();
    kernel_splash_update("Parsing Multiboot Structure");

    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: initializing GDT...\n");
    global_descriptor_table_initialize(&global_descriptor_table, &task_state_segment);
    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: loading GDT into CPU...\n");
    global_descriptor_table_load(&global_descriptor_table);
    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: GDT loaded successfully!\n");
    write_global_descriptor_table(&com1, &global_descriptor_table);
    kernel_splash_update("GDT & Task State Segment");

    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: initializing IDT...\n");
    interrupt_descriptor_table_initialize(&interrupt_descriptor_table);
    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: loading IDT into CPU...\n");
    interrupt_descriptor_table_load(&interrupt_descriptor_table);
    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: IDT loaded successfully!\n");
    kernel_splash_update("Interrupt Descriptor Table");

    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: initializing clock policy...\n");
    clock_initialize();
    write_clock_info(&com1);
    kernel_splash_update("Hardware Clock Timer");

    cpu_topology_initialize();
    write_cpu_topology_info(&com1);
    kernel_splash_update("CPU Topology & MP Spec");

    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: initializing runtime paging...\n");
    paging_initialize_runtime();
    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: runtime paging initialized successfully!\n");
    kernel_vmm_initialize();
    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: kernel VMM initialized successfully!\n");
    kernel_splash_update("Runtime Paging & VMM");

    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: initializing PMM...\n");
    write_pmm_strategy_info(&com1);
    physical_memory_manager_initialize();
    write_pmm_pass_1_info(&com1);
    const PhysicalMemoryManagerBootMapRestriction_t boot_map_restriction =
        physical_memory_manager_restrict_boot_mapping();
    write_boot_map_record(&com1, &boot_map_restriction);
    kernel_splash_update("Physical Memory Manager Pass 1");

    advanced_configuration_and_power_interface_madt_initialize();
    numa_policy_initialize();
    kernel_splash_update("ACPI MADT Discovery");

    write_pmm_pass_2_start_info(&com1);
    physical_memory_manager_extend_mapping();
    write_pmm_ready_info(&com1);
    kernel_splash_update("Physical Memory Manager Pass 2");

    kernel_heap_initialize();
    write_heap_info(&com1);
    kernel_splash_update("Kernel Dynamic Heap");

    bool frame_arena_ok = kernel_frame_arena_initialize(KERNEL_FRAME_ARENA_DEFAULT_CAPACITY_BYTES);
    bool stack_allocator_ok = kernel_stack_allocator_initialize(KERNEL_STACK_ALLOCATOR_DEFAULT_CAPACITY_BYTES);
    bool pool_allocator_ok = kernel_pool_allocator_initialize(KERNEL_POOL_ALLOCATOR_DEFAULT_OBJECT_SIZE,
                                                              KERNEL_POOL_ALLOCATOR_DEFAULT_OBJECT_COUNT);
    bool pinned_ok = kernel_pinned_memory_initialize();
    write_core_allocators_info(&com1, frame_arena_ok, stack_allocator_ok, pool_allocator_ok, pinned_ok);

    bool ring_buffer_ok =
        kernel_ring_buffer_initialize(KERNEL_RING_BUFFER_DEFAULT_SLOT_SIZE, KERNEL_RING_BUFFER_DEFAULT_SLOT_COUNT);
    write_ring_buffer_info(&com1, ring_buffer_ok);
    kernel_splash_update("Core Allocators (Slab, Pool, Ring)");

    write_heap_extended_info(&com1);

    write_pmm_buddy_info(&com1);

    advanced_configuration_and_power_interface_madt_initialize();
    write_acpi_tables_info(&com1);
    if (boot_command_line_holds(ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_PRINT_TABLES_OPTION))
        write_advanced_configuration_and_power_interface_tables(&com1);
    write_acpi_madt_info(&com1);
    write_acpi_madt_record(&com1);
    advanced_configuration_and_power_interface_memory_mapped_configuration_initialize();
    write_advanced_configuration_and_power_interface_memory_mapped_configuration_record(&com1);
    peripheral_component_interconnect_express_initialize();
    write_peripheral_component_interconnect_express_record(&com1);
    advanced_configuration_and_power_interface_mode_initialize();
    write_acpi_mode_record(&com1);
    advanced_configuration_and_power_interface_power_management_timer_initialize();
    advanced_configuration_and_power_interface_machine_language_initialize(kernel_processor_sleep_monitor_implemented(),
                                                                           kernel_interrupt_model());
    write_acpi_machine_language_record(&com1);
    write_advanced_configuration_and_power_interface_power_management_timer_record(&com1);
    write_advanced_configuration_and_power_interface_processor_idle_record(&com1);
    write_advanced_configuration_and_power_interface_interrupt_routing_record(&com1);

    if (advanced_configuration_and_power_interface_madt_is_available())
    {
        const AdvancedConfigurationAndPowerInterfaceMadtState_t *madt =
            advanced_configuration_and_power_interface_madt();

        for (uint32_t slot = 0u; slot < madt->processor_count; ++slot)
            (void) cpu_topology_register_discovered_apic_id(madt->processors[slot].apic_id);

        write_cpu_topology_madt_sync_info(&com1);
    }

    write_acpi_ioapics_info(&com1);

    write_acpi_isos_info(&com1);

    write_acpi_isa_routing_info(&com1);

    kernel_splash_update("ACPI ISA Routing Scaffold");
    input_output_advanced_programmable_interrupt_controller_initialize_routing_scaffold();
    write_ioapic_scaffold_info(&com1);
    input_output_advanced_programmable_interrupt_controller_set_isa_route_destination(1u,
                                                                                      cpu_topology_get_local_apic_id());

    write_ioapic_routes_info(&com1);
    kernel_splash_update("IOAPIC Dynamic Routing & Routes");

    if (advanced_pic_timer_backend_late_initialize())
    {
        advanced_pic_ipi_initialize(advanced_pic_timer_backend_get_local_apic_virtual_base());
        write_apic_late_init_state_info(&com1);

        kernel_symmetric_multiprocessing_try_start_discovered_aps(&com1);

        if (kernel_policy_enable_ioapic_keyboard_owner())
        {
            if (input_output_advanced_programmable_interrupt_controller_enable_isa_route(1u))
            {
                programmable_interrupt_controller_set_mask(1u);
                interrupt_request_set_keyboard_owner_is_apic(1u);

                write_ioapic_keyboard_handoff_info(&com1, 1u);
            }
            else
            {
                write_ioapic_keyboard_handoff_info(&com1, 0u);
            }
        }
        else
        {
            write_ioapic_keyboard_policy_fallback_info(&com1);
        }

        if (kernel_policy_calibrate_apic_timer() && advanced_pic_timer_backend_calibrate_with_pit())
        {
            write_apic_calibration_info(&com1);
            write_apic_owner_handoff_info(
                &com1, advanced_pic_timer_backend_enable_periodic_mode(interrupt_request_get_timer_frequency_hz()));
        }
        else
        {
            write_apic_calibration_skipped_info(&com1);
        }
    }
    else
    {
        write_apic_late_init_skipped_info(&com1);
    }
    kernel_splash_update("Symmetric Multiprocessing & Timers");

#if defined(LPL_KERNEL_ENABLE_SMOKE_TESTS)
    kernel_test_run_stage(KERNEL_TEST_STAGE_INITIALIZATION, &com1);
    kernel_splash_update("Kernel Tests");
#endif

    peripheral_component_interconnect_scan();
    write_peripheral_component_interconnect_info(&com1);
    write_peripheral_component_interconnect_function_records(&com1);
    kernel_machine_report(&com1);
    kernel_idle_states_report(&com1);
    kernel_energy_counter_initialize();
    kernel_energy_report(&com1);
    kernel_splash_update("PCI Bus Enumeration");

    kernel_bring_up_virtio_display();

    write_keyboard_runtime_info(&com1);

    framebuffer_init();
    framebuffer_report(&com1);
}

/**
 * @brief Runs the application of the build's profile until its user leaves it.
 *
 * @return false when it could not start.
 */
static bool kernel_run_application(void)
{
    if (hardware_abstraction_layer_display_available())
    {
#if defined(LPL_PLUGIN_UNAVAILABLE)
        serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: client app unavailable (no engine module)\n");
        kernel_sysmon_run(&com1);
        return true;
#else
        const uint8_t *cartridge = NULL;
        uint32_t cartridge_size = 0u;
        if (boot_module_find("world.lplpak", &cartridge, &cartridge_size))
            return libengine_client_app_run(cartridge, cartridge_size);
        return libengine_client_app_run(NULL, 0u);
#endif
    }

    kernel_splash_finish();
    terminal_write_string(WELCOME_MESSAGE);
    terminal_setcolor(vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK));
    terminal_write_string("[" KERNEL_SYSTEM_STRING "]: loading ...\n\n");
    terminal_setcolor(vga_entry_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK));
    terminal_write_string(kernel_identity_configuration());
    terminal_setcolor(vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK));
#if defined(LPL_PLUGIN_UNAVAILABLE)
    kernel_console_run_interactive_loop(&com1);
    return true;
#else
    return libengine_server_app_run();
#endif
}

/**
 * @brief Turns the machine off; on one that stays on, says why on COM1 and returns, and boot.S halts it.
 */
static void kernel_turn_machine_off(void)
{
    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: turning the machine off\n");

    const uint8_t outcome = (uint8_t) advanced_configuration_and_power_interface_turn_machine_off();

    serial_write_string(&com1, "[" KERNEL_SYSTEM_STRING "]: the machine is still on: ");
    serial_write_string(&com1, advanced_configuration_and_power_interface_soft_off_outcome_name(outcome));
    serial_write_string(&com1, "\n");
}

/**
 * @brief Kernel entry point, called by boot.S between the global constructors and destructors.
 *
 * @note The engine module is optional: when LplPlugin is absent, config.sh drops libengine from
 *       SYSTEM_HEADER_PROJECTS (so libengine.h is never installed into the sysroot) and the
 *       Makefile sets LPL_PLUGIN_UNAVAILABLE. The libengine.h include sits under the same guard
 *       as the calls here, or the plain-kernel fallback stops compiling.
 */
void kernel_main(void)
{
    kernel_stack_guard_arm();

    kernel_protect_read_only_sections();
    kernel_register_bounded_queues();
    kernel_declare_reconciler_contract();
    kernel_backpressure_report(&com1);
    kernel_console_report_surface(&com1);

#if defined(LPL_KERNEL_ENABLE_SMOKE_TESTS)
    kernel_test_run_stage(KERNEL_TEST_STAGE_BOOTED, &com1);
#endif

    kernel_report_live_checks();

#if defined(LPL_KERNEL_ENABLE_SMOKE_TESTS)
    kernel_test_run_stage(KERNEL_TEST_STAGE_PUBLISHED, &com1);
#endif

    if (kernel_run_application())
        kernel_turn_machine_off();
}

__attribute__((destructor)) void kernel_cleanup(void)
{
    terminal_setcolor(vga_entry_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK));
    terminal_write_string("\n[" KERNEL_SYSTEM_STRING "]: exiting ... panic!\n");
}
