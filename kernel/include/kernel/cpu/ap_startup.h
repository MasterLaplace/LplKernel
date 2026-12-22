/**************************************************************************
 * LplKernel - A Simple C Kernel for Laplace
 *
 * LplKernel is a C kernel iso for Laplace. It is a simple kernel that
 * provides a basic set of features to run a C program.
 *
 * This file is part of the LplKernel project that is under the MIT License.
 * https://opensource.org/license/mit
 * Copyright © 2026 by @MasterLaplace, All rights reserved.
 *
 * LplKernel is free software: you can use, copy, modify, merge, publish and
 * distribute it under the terms of the MIT License, provided this copyright
 * notice and the permission notice are kept. See the LICENSE file.
 *
 * @file ap_startup.h
 * @brief Application processor startup entry point and CPU initialization.
 *
 * @author @MasterLaplace
 * @version 0.0.0
 * @date 2026-03-17
 **************************************************************************/

#ifndef KERNEL_CPU_APPLICATION_PROCESSOR_STARTUP_H
#define KERNEL_CPU_APPLICATION_PROCESSOR_STARTUP_H

#include <kernel/cpu/ap_bootstrap.h>
#include <kernel/cpu/apic.h>
#include <kernel/cpu/cpu_topology.h>
#include <kernel/cpu/gdt.h>
#include <kernel/cpu/idt.h>
#include <kernel/cpu/paging.h>
#include <kernel/drivers/serial.h>
#include <kernel/memory/heap.h>
#include <stddef.h>
#include <stdint.h>

extern void *boot_page_directory;
extern void *boot_page_tables;
extern InterruptDescriptorTable_t interrupt_descriptor_table;

/**
 * @brief Local CPU context for an Application Processor (AP) during startup.
 *
 * Stores APIC ID, logical slot, and initialization status for the AP.
 * This is used by the AP during its startup sequence to identify itself and
 * report back to the BSP.
 */
typedef struct APLocalContext {
    uint32_t apic_id;
    uint32_t logical_slot;
    uint8_t initialized;
} ApplicationProcessorLocalContext_t;

/**
 * @brief Get kernel CR3 (page directory physical address).
 *
 * Used by APs to set up the same paging context as BSP.
 *
 * @return Physical address of kernel page directory.
 */
extern uint32_t application_processor_startup_get_kernel_cr3(void);

/**
 * @brief Set serial port for AP telemetry output.
 *
 * Must be called during BSP initialization to enable AP logging.
 *
 * @param serial_port Pointer to COM1 serial port struct.
 */
extern void application_processor_startup_set_serial_port(Serial_t *serial_port);

/**
 * @brief Ensure low identity mapping is present in kernel CR3 for AP bootstrap.
 *
 * AP trampoline executes in low physical memory before jumping to higher-half
 * mapped code. This helper restores PDE[0] mapping when it was cleared.
 *
 * @return Non-zero when identity mapping is available after the call.
 */
extern uint8_t application_processor_startup_ensure_low_identity_mapping(void);

/**
 * @brief Initialize AP CPU after protected mode transition.
 *
 * Called by AP after real→protected mode jump.
 * Sets up GDT, IDT, paging, APIC ID registration, and domain affinity.
 *
 * @param apic_id Physical APIC ID of this AP, an x2APIC ID in x2APIC mode.
 * @param logical_slot Compacted logical CPU slot from topology.
 * @param stack_top Virtual address of AP's stack top.
 */
extern void application_processor_startup_initialize_cpu(uint32_t apic_id, uint32_t logical_slot, void *stack_top);

/**
 * @brief Record a successful AP bootstrap acknowledgement.
 *
 * Used by BSP after INIT/SIPI + trampoline acknowledgement while full AP
 * protected-mode handoff is still being integrated.
 *
 * @param apic_id Physical APIC ID of this AP, an x2APIC ID in x2APIC mode.
 * @param logical_slot Compacted logical CPU slot from topology.
 */
extern void application_processor_startup_report_bootstrap_ack(uint32_t apic_id, uint32_t logical_slot);

/**
 * @brief Return number of APs that reported online via startup initialization.
 */
extern uint32_t application_processor_startup_get_reported_online_count(void);

/**
 * @brief Return last APIC ID reported online during AP startup.
 *
 * @return That APIC ID, or CPU_TOPOLOGY_NO_PROCESSOR before any AP reported.
 */
extern uint32_t application_processor_startup_get_last_reported_apic_id(void);

/**
 * @brief Count the records of control registers the APs made as they entered C, one per AP.
 *
 * @return How many APs recorded their CR0 and CR4, read on themselves before anything else.
 */
extern uint32_t application_processor_startup_count_control_register_records(void);

/**
 * @brief Count the records whose CR0 or CR4 differ from the calling CPU's.
 *
 * @details Called on the bootstrap CPU, it says whether every AP runs with the bootstrap CPU's
 *          control registers: write protection, caching and the SSE enables included. A bit the
 *          bootstrap CPU sets after the APs started counts as a difference.
 *
 * @return How many APs differ; 0 when none recorded.
 */
extern uint32_t application_processor_startup_count_control_register_mismatches(void);

/**
 * @brief Count the records whose page attribute table differs from the calling CPU's.
 *
 * @details Each AP records its table once it has programmed it. Two processors that disagree on the type of an
 *          entry would give one page two memory types.
 *
 * @return How many APs differ; 0 when none recorded, or without the table.
 */
extern uint32_t application_processor_startup_count_page_attribute_table_mismatches(void);

/**
 * @brief Get this AP's APIC ID.
 * @return Physical APIC ID, an x2APIC ID in x2APIC mode; 0 if not initialized.
 */
extern uint32_t application_processor_startup_get_apic_id(void);

/**
 * @brief Get this AP's logical CPU slot.
 * @return Logical slot; 0 if not initialized.
 */
extern uint32_t application_processor_startup_get_logical_slot(void);

/**
 * @brief Check if AP initialization is complete.
 * @return Non-zero if AP has been initialized.
 */
extern uint8_t application_processor_startup_is_initialized(void);

/**
 * @brief Main event loop for AP (after initialization): parks the processor, which has nothing to run, at the deepest
 *        depth it may enter (@ref kernel_processor_park), for good.
 *
 * In a full scheduler, this would wait for work or interrupts.
 */
extern void application_processor_startup_main_loop(void);

#endif /* KERNEL_CPU_APPLICATION_PROCESSOR_STARTUP_H */
