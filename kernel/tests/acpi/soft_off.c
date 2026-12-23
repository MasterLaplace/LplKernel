#include "fixtures/soft_off.h"
#include "made_up_table.h"
#include "simulated_host.h"

#include <kernel/acpi/soft_off.h>
#include <kernel/testing/test.h>

#include <stdint.h>
#include <string.h>

KERNEL_TEST_SUITE(advanced_configuration_and_power_interface_soft_off, KERNEL_TEST_STAGE_INITIALIZATION);

#define SOFT_OFF_TEST_OUTCOME(name) ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SOFT_OFF_##name
#define SOFT_OFF_TEST_ACCESS(kind)  ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SIMULATED_##kind

/**
 * @name The made-up platform
 * @{
 */
#define SOFT_OFF_TEST_PM1A_STATUS   0x400u      /**< PM1a_EVT_BLK: PM1a_STS, then PM1a_EN at 0x402. */
#define SOFT_OFF_TEST_PM1B_STATUS   0x440u      /**< PM1b_EVT_BLK. */
#define SOFT_OFF_TEST_PM1A_CONTROL  0x404u      /**< PM1a_CNT_BLK. */
#define SOFT_OFF_TEST_PM1B_CONTROL  0x444u      /**< PM1b_CNT_BLK. */
#define SOFT_OFF_TEST_GPE0          0x420u      /**< GPE0_BLK, 8 bytes: GPE0_STS, then GPE0_EN at 0x424. */
#define SOFT_OFF_TEST_GPE1          0x430u      /**< GPE1_BLK, 4 bytes: GPE1_STS, then GPE1_EN at 0x432. */
#define SOFT_OFF_TEST_TOLD_TTS      0x510u      /**< Where the made-up `\_TTS` writes the state it is given. */
#define SOFT_OFF_TEST_TOLD_PTS      0x511u      /**< Where the made-up `\_PTS` writes it. */
#define SOFT_OFF_TEST_SLEEP_CONTROL 0x600u      /**< SLEEP_CONTROL_REG, as a port. */
#define SOFT_OFF_TEST_SLEEP_STATUS  0x601u      /**< SLEEP_STATUS_REG, as a port. */
#define SOFT_OFF_TEST_DEVICE        0xFED1F000u /**< SLEEP_CONTROL_REG, as memory; SLEEP_STATUS_REG is 4 bytes on. */
#define SOFT_OFF_TEST_PROTECTED     0xCF8u      /**< The first of eight ports ACPI may not reach. */
#define SOFT_OFF_TEST_CONTROL       0x3803u     /**< What PM1a_CNT reads: SCI_EN, BM_RLD, an old type and SLP_EN. */
/** @} */

#define SOFT_OFF_TEST_EVENTS       0xC731u     /**< Every status bit PM1_STS defines. */
#define SOFT_OFF_TEST_NOT_LOGGED   0xFFFFFFFFu /**< What soft_off_test_write gives for a write the log does not hold. */
#define SOFT_OFF_TEST_WAITED_100NS (20u * 10000000u) /**< Ten seconds after each of the two writes of SLP_EN. */
#define SOFT_OFF_TEST_TABLE        512u              /**< Bytes of AML the largest made-up table holds, and more. */

static AdvancedConfigurationAndPowerInterfaceSimulatedHost_t soft_off_test_host;
static AdvancedConfigurationAndPowerInterfaceMachineLanguageLoad_t soft_off_test_load;
static AdvancedConfigurationAndPowerInterfaceFixedDescription_t soft_off_test_fadt;
static uint8_t soft_off_test_bytes[MADE_UP_TABLE_HEADER + SOFT_OFF_TEST_TABLE];

/**
 * @brief A register of @p bits bits at @p address of the address space @p space.
 */
static AdvancedConfigurationAndPowerInterfaceGenericAddress_t soft_off_test_register(uint8_t space, uint64_t address,
                                                                                     uint8_t bits)
{
    const AdvancedConfigurationAndPowerInterfaceGenericAddress_t reg = {
        .address = address,
        .space = space,
        .bit_width = bits,
    };

    return reg;
}

/**
 * @brief A register of @p bits bits at port @p port.
 */
static AdvancedConfigurationAndPowerInterfaceGenericAddress_t soft_off_test_port(uint16_t port, uint8_t bits)
{
    return soft_off_test_register(ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SPACE_SYSTEM_INPUT_OUTPUT, port, bits);
}

/**
 * @brief Loads the made-up table @p aml on a fresh host, beside the FADT of a platform with fixed hardware: both PM1
 *        groups and both GPE blocks.
 */
static bool soft_off_test_open(KernelTest_t *test, const uint8_t *aml, uint32_t length)
{
    advanced_configuration_and_power_interface_simulated_host_open(&soft_off_test_host);
    (void) advanced_configuration_and_power_interface_simulated_host_set_port(
        &soft_off_test_host, SOFT_OFF_TEST_PM1A_CONTROL, SOFT_OFF_TEST_CONTROL);

    memset(&soft_off_test_fadt, 0, sizeof(soft_off_test_fadt));
    soft_off_test_fadt.present = true;
    soft_off_test_fadt.power_management_event_blocks[0] = soft_off_test_port(SOFT_OFF_TEST_PM1A_STATUS, 32u);
    soft_off_test_fadt.power_management_event_blocks[1] = soft_off_test_port(SOFT_OFF_TEST_PM1B_STATUS, 32u);
    soft_off_test_fadt.power_management_control_blocks[0] = soft_off_test_port(SOFT_OFF_TEST_PM1A_CONTROL, 16u);
    soft_off_test_fadt.power_management_control_blocks[1] = soft_off_test_port(SOFT_OFF_TEST_PM1B_CONTROL, 16u);
    soft_off_test_fadt.general_purpose_event_blocks[0] = soft_off_test_port(SOFT_OFF_TEST_GPE0, 64u);
    soft_off_test_fadt.general_purpose_event_blocks[1] = soft_off_test_port(SOFT_OFF_TEST_GPE1, 32u);
    soft_off_test_fadt.general_purpose_event_block_lengths[0] = 8u;
    soft_off_test_fadt.general_purpose_event_block_lengths[1] = 4u;

    return kernel_test_check(test, length <= SOFT_OFF_TEST_TABLE, "the made-up table fits") &&
           made_up_load_on(test, &soft_off_test_load, &soft_off_test_host.host, soft_off_test_bytes, 2u, aml, length);
}

/**
 * @brief Makes the platform a hardware-reduced one, whose sleep registers are @p control and @p status.
 */
static void soft_off_test_reduce(AdvancedConfigurationAndPowerInterfaceGenericAddress_t control,
                                 AdvancedConfigurationAndPowerInterfaceGenericAddress_t status)
{
    memset(&soft_off_test_fadt, 0, sizeof(soft_off_test_fadt));
    soft_off_test_fadt.present = true;
    soft_off_test_fadt.hardware_reduced = true;
    soft_off_test_fadt.sleep_control_register = control;
    soft_off_test_fadt.sleep_status_register = status;
}

/**
 * @brief Turns the made-up platform off, its accesses counted from here.
 */
static uint8_t soft_off_test_run(void)
{
    soft_off_test_host.access_count = 0u;
    soft_off_test_host.clock_100ns = 0u;
    return (uint8_t) advanced_configuration_and_power_interface_soft_off(&soft_off_test_load, &soft_off_test_fadt);
}

/**
 * @brief Closes the load and the host, once the evaluations are found to leave nothing behind.
 */
static void soft_off_test_close(KernelTest_t *test)
{
    kernel_test_check(test,
                      soft_off_test_load.evaluation.frame_count == 0u && soft_off_test_load.heap.stale_handles == 0u &&
                          soft_off_test_host.outstanding_maps == 0u,
                      "no frame, stale handle or mapping is left behind");
    advanced_configuration_and_power_interface_machine_language_close(&soft_off_test_load);
    advanced_configuration_and_power_interface_simulated_host_close(&soft_off_test_host);
}

/**
 * @brief Whether @p access writes @p value, @p width bytes wide, at @p where: a port, or a physical address past
 *        the I/O space.
 */
static bool soft_off_test_writes(const AdvancedConfigurationAndPowerInterfaceSimulatedAccess_t *access, uint64_t where,
                                 uint8_t width, uint32_t value)
{
    const bool found = (where > UINT16_MAX) ?
                           access->kind == SOFT_OFF_TEST_ACCESS(MEMORY_WRITE) && access->address == where :
                           access->kind == SOFT_OFF_TEST_ACCESS(PORT_WRITE) && access->port == where;

    return found && access->width == width && access->value == value;
}

/**
 * @brief Where the log holds the first such write after the access @p after, or SOFT_OFF_TEST_NOT_LOGGED; an @p after
 *        that is not logged gives the same, so that calls chained in an order fail as a whole.
 */
static uint32_t soft_off_test_write_after(uint32_t after, uint64_t where, uint8_t width, uint32_t value)
{
    if (after == SOFT_OFF_TEST_NOT_LOGGED)
        return SOFT_OFF_TEST_NOT_LOGGED;
    for (uint32_t index = after + 1u; index < soft_off_test_host.access_count &&
                                      index < ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SIMULATED_HOST_MAX_ACCESSES;
         ++index)
        if (soft_off_test_writes(&soft_off_test_host.accesses[index], where, width, value))
            return index;
    return SOFT_OFF_TEST_NOT_LOGGED;
}

/**
 * @brief Where the log holds the first such write, or SOFT_OFF_TEST_NOT_LOGGED.
 */
static uint32_t soft_off_test_write(uint64_t where, uint8_t width, uint32_t value)
{
    if (soft_off_test_host.access_count != 0u &&
        soft_off_test_writes(&soft_off_test_host.accesses[0], where, width, value))
        return 0u;
    return soft_off_test_write_after(0u, where, width, value);
}

/**
 * @brief The writes the log holds, to ports and to memory.
 */
static uint32_t soft_off_test_write_count(void)
{
    uint32_t writes = 0u;

    for (uint32_t index = 0u; index < soft_off_test_host.access_count &&
                              index < ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SIMULATED_HOST_MAX_ACCESSES;
         ++index)
        writes += soft_off_test_host.accesses[index].kind == SOFT_OFF_TEST_ACCESS(PORT_WRITE) ||
                  soft_off_test_host.accesses[index].kind == SOFT_OFF_TEST_ACCESS(MEMORY_WRITE);
    return writes;
}

/**
 * @brief Whether every GPE was disabled, then its status cleared, between the accesses @p after and @p before.
 */
static bool soft_off_test_events_silenced(uint32_t after, uint32_t before)
{
    static const uint16_t enables[] = {0x424u, 0x425u, 0x426u, 0x427u, 0x432u, 0x433u};
    static const uint16_t statuses[] = {0x420u, 0x421u, 0x422u, 0x423u, 0x430u, 0x431u};

    for (uint32_t index = 0u; index < sizeof(enables) / sizeof(enables[0]); ++index)
    {
        const uint32_t disabled = soft_off_test_write_after(after, enables[index], 1u, 0u);

        if (soft_off_test_write_after(disabled, statuses[index], 1u, 0xFFu) >= before)
            return false;
    }
    return true;
}

/**
 * @brief The firmware is told first, `\_TTS` then `\_PTS`; the events are silenced; the types are written alone, then
 *        with SLP_EN, and SLP_EN once more ten seconds later. Bits the registers held are kept.
 */
KERNEL_TEST(fixed_hardware_is_turned_off_in_the_order_acpi_gives)
{
    if (!soft_off_test_open(test, soft_off_two_types_aml, (uint32_t) sizeof(soft_off_two_types_aml)))
        return;

    const uint8_t outcome = soft_off_test_run();
    const uint32_t transition = soft_off_test_write(SOFT_OFF_TEST_TOLD_TTS, 1u, 5u);
    const uint32_t prepare = soft_off_test_write_after(transition, SOFT_OFF_TEST_TOLD_PTS, 1u, 5u);
    const uint32_t type_a = soft_off_test_write_after(prepare, SOFT_OFF_TEST_PM1A_CONTROL, 2u, 0x1403u);
    const uint32_t type_b = soft_off_test_write_after(type_a, SOFT_OFF_TEST_PM1B_CONTROL, 2u, 0x1C03u);
    const uint32_t enable_a = soft_off_test_write_after(type_b, SOFT_OFF_TEST_PM1A_CONTROL, 2u, 0x3403u);
    const uint32_t enable_b = soft_off_test_write_after(enable_a, SOFT_OFF_TEST_PM1B_CONTROL, 2u, 0x3C03u);
    const uint32_t again_a = soft_off_test_write_after(enable_b, SOFT_OFF_TEST_PM1A_CONTROL, 2u, 0x3403u);

    kernel_test_check(test, prepare != SOFT_OFF_TEST_NOT_LOGGED, "_TTS is given 5, then _PTS");
    kernel_test_check(test, type_b != SOFT_OFF_TEST_NOT_LOGGED, "then each register its type, without SLP_EN");
    kernel_test_check(test, enable_b != SOFT_OFF_TEST_NOT_LOGGED, "then the same with SLP_EN");
    kernel_test_check(test, soft_off_test_events_silenced(prepare, type_a),
                      "every GPE is disabled, then its status cleared, in between");
    kernel_test_check(
        test,
        soft_off_test_write_after(prepare, SOFT_OFF_TEST_PM1A_STATUS, 2u, SOFT_OFF_TEST_EVENTS) < type_a &&
            soft_off_test_write_after(prepare, SOFT_OFF_TEST_PM1B_STATUS, 2u, SOFT_OFF_TEST_EVENTS) < type_a,
        "so is the status of the fixed events");
    kernel_test_check(
        test, soft_off_test_write_after(again_a, SOFT_OFF_TEST_PM1B_CONTROL, 2u, 0x3C03u) != SOFT_OFF_TEST_NOT_LOGGED,
        "SLP_EN is written a second time");
    kernel_test_check(test, soft_off_test_write_count() == 22u, "nothing else is written");
    kernel_test_check(test,
                      outcome == SOFT_OFF_TEST_OUTCOME(STILL_RUNNING) &&
                          soft_off_test_host.clock_100ns == SOFT_OFF_TEST_WAITED_100NS,
                      "a machine that still runs is said so after ten seconds each time");
    kernel_test_measure(test, "writes", soft_off_test_write_count());
    soft_off_test_close(test);
}

/**
 * @brief A `\_S5` of one Integer gives PM1a_CNT's type in its low byte and PM1b_CNT's in the next, as ACPICA reads it.
 */
KERNEL_TEST(one_integer_gives_both_types)
{
    if (!soft_off_test_open(test, soft_off_one_integer_aml, (uint32_t) sizeof(soft_off_one_integer_aml)))
        return;
    kernel_test_check(test, soft_off_test_run() == SOFT_OFF_TEST_OUTCOME(STILL_RUNNING), "the registers are written");
    kernel_test_check(test, soft_off_test_write(SOFT_OFF_TEST_PM1A_CONTROL, 2u, 0x3403u) != SOFT_OFF_TEST_NOT_LOGGED,
                      "PM1a_CNT gets type 5");
    kernel_test_check(test, soft_off_test_write(SOFT_OFF_TEST_PM1B_CONTROL, 2u, 0x3C03u) != SOFT_OFF_TEST_NOT_LOGGED,
                      "PM1b_CNT gets type 7");
    soft_off_test_close(test);
}

/**
 * @brief A platform with the first PM1 group and no GPE has nothing written elsewhere.
 */
KERNEL_TEST(a_platform_without_a_second_group_is_turned_off_by_the_first)
{
    if (!soft_off_test_open(test, soft_off_one_integer_aml, (uint32_t) sizeof(soft_off_one_integer_aml)))
        return;
    memset(&soft_off_test_fadt.power_management_event_blocks[1], 0,
           sizeof(soft_off_test_fadt.power_management_event_blocks[1]));
    memset(&soft_off_test_fadt.power_management_control_blocks[1], 0,
           sizeof(soft_off_test_fadt.power_management_control_blocks[1]));
    memset(soft_off_test_fadt.general_purpose_event_blocks, 0, sizeof(soft_off_test_fadt.general_purpose_event_blocks));
    memset(soft_off_test_fadt.general_purpose_event_block_lengths, 0,
           sizeof(soft_off_test_fadt.general_purpose_event_block_lengths));
    kernel_test_check(test, soft_off_test_run() == SOFT_OFF_TEST_OUTCOME(STILL_RUNNING), "the register is written");
    kernel_test_check(test,
                      soft_off_test_write(SOFT_OFF_TEST_PM1A_CONTROL, 2u, 0x3403u) != SOFT_OFF_TEST_NOT_LOGGED &&
                          soft_off_test_write_count() == 4u,
                      "PM1a_STS once, PM1a_CNT three times, and nothing else");
    soft_off_test_close(test);
}

/**
 * @brief A hardware-reduced platform has WAK_STS cleared, then the first type and SLP_EN written to
 *        SLEEP_CONTROL_REG, one byte, whether the registers are ports or memory.
 */
KERNEL_TEST(a_hardware_reduced_platform_is_turned_off_by_its_sleep_register)
{
    static const uint64_t places[2][2] = {
        {SOFT_OFF_TEST_SLEEP_CONTROL, SOFT_OFF_TEST_SLEEP_STATUS},
        {SOFT_OFF_TEST_DEVICE,        SOFT_OFF_TEST_DEVICE + 4u },
    };
    static const uint8_t spaces[2] = {
        ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SPACE_SYSTEM_INPUT_OUTPUT,
        ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SPACE_SYSTEM_MEMORY,
    };

    for (uint32_t place = 0u; place < 2u; ++place)
    {
        if (!soft_off_test_open(test, soft_off_two_types_aml, (uint32_t) sizeof(soft_off_two_types_aml)))
            return;
        soft_off_test_reduce(soft_off_test_register(spaces[place], places[place][0], 8u),
                             soft_off_test_register(spaces[place], places[place][1], 8u));
        kernel_test_check(test, soft_off_test_run() == SOFT_OFF_TEST_OUTCOME(STILL_RUNNING), "the register is written");

        const uint32_t prepare = soft_off_test_write(SOFT_OFF_TEST_TOLD_PTS, 1u, 5u);
        const uint32_t awake = soft_off_test_write_after(prepare, places[place][1], 1u, 0x80u);
        const uint32_t off = soft_off_test_write_after(awake, places[place][0], 1u, 0x34u);

        kernel_test_check(test, off != SOFT_OFF_TEST_NOT_LOGGED,
                          "_PTS runs, WAK_STS is cleared, then the type is written with SLP_EN");
        kernel_test_check(test,
                          soft_off_test_write_after(off, places[place][0], 1u, 0x34u) != SOFT_OFF_TEST_NOT_LOGGED &&
                              soft_off_test_write_count() == 5u,
                          "the type is written a second time, and nothing else is");
        soft_off_test_close(test);
    }
}

/**
 * @brief Without a type to write, the machine is left as it is: the firmware is not even told.
 */
KERNEL_TEST(a_platform_that_gives_no_type_is_left_alone)
{
    static const struct {
        const uint8_t *aml;
        uint32_t length;
        const char *claim;
    } tables[] = {
        {soft_off_no_type_aml,       (uint32_t) sizeof(soft_off_no_type_aml),       "no _S5: nothing is written"      },
        {soft_off_empty_package_aml, (uint32_t) sizeof(soft_off_empty_package_aml), "an empty _S5: nothing is written"},
        {soft_off_string_type_aml,   (uint32_t) sizeof(soft_off_string_type_aml),
         "a String for a type: nothing is written"                                                                    },
    };

    for (uint32_t table = 0u; table < sizeof(tables) / sizeof(tables[0]); ++table)
    {
        if (!soft_off_test_open(test, tables[table].aml, tables[table].length))
            return;
        kernel_test_check(test,
                          soft_off_test_run() == SOFT_OFF_TEST_OUTCOME(NO_TYPE) && soft_off_test_write_count() == 0u,
                          tables[table].claim);
        soft_off_test_close(test);
    }
}

/**
 * @brief Checks that the made-up platform, turned off, is found out of reach and is written nothing.
 */
static void soft_off_test_check_left_alone(KernelTest_t *test, const char *claim)
{
    kernel_test_check(
        test, soft_off_test_run() == SOFT_OFF_TEST_OUTCOME(UNREACHABLE) && soft_off_test_write_count() == 0u, claim);
}

/**
 * @brief A platform whose registers this layer does not reach is not touched, nor its firmware told.
 */
KERNEL_TEST(a_platform_whose_registers_are_out_of_reach_is_left_alone)
{
    const AdvancedConfigurationAndPowerInterfaceGenericAddress_t memory = soft_off_test_register(
        ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SPACE_SYSTEM_MEMORY, SOFT_OFF_TEST_DEVICE, 16u);
    const AdvancedConfigurationAndPowerInterfaceGenericAddress_t absent = {0};

    if (!soft_off_test_open(test, soft_off_two_types_aml, (uint32_t) sizeof(soft_off_two_types_aml)))
        return;

    soft_off_test_fadt.present = false;
    soft_off_test_check_left_alone(test, "no FADT");

    soft_off_test_fadt.present = true;
    soft_off_test_fadt.power_management_control_blocks[0] = memory;
    soft_off_test_check_left_alone(test, "PM1a_CNT outside the I/O space");

    soft_off_test_fadt.power_management_control_blocks[0] = soft_off_test_port(SOFT_OFF_TEST_PM1A_CONTROL, 16u);
    soft_off_test_fadt.power_management_control_blocks[1] = memory;
    soft_off_test_check_left_alone(test, "PM1b_CNT outside the I/O space");

    soft_off_test_fadt.power_management_control_blocks[1] = soft_off_test_port(SOFT_OFF_TEST_PROTECTED, 16u);
    soft_off_test_check_left_alone(test, "PM1b_CNT on a protected port");

    soft_off_test_reduce(soft_off_test_port(SOFT_OFF_TEST_SLEEP_CONTROL, 8u), absent);
    soft_off_test_check_left_alone(test, "a hardware-reduced platform without SLEEP_STATUS_REG");

    soft_off_test_reduce(soft_off_test_port(SOFT_OFF_TEST_PROTECTED, 8u),
                         soft_off_test_port(SOFT_OFF_TEST_SLEEP_STATUS, 8u));
    soft_off_test_check_left_alone(test, "SLEEP_CONTROL_REG on a protected port");
    soft_off_test_close(test);
}

/**
 * @brief A GPE block whose enables, or whose status alone, lie on protected ports is not written, and does not keep the
 *        machine on.
 */
KERNEL_TEST(a_gpe_block_on_protected_ports_is_left_alone)
{
    static const uint16_t blocks[] = {SOFT_OFF_TEST_PROTECTED - 2u, SOFT_OFF_TEST_PROTECTED + 6u};

    for (uint32_t block = 0u; block < sizeof(blocks) / sizeof(blocks[0]); ++block)
    {
        if (!soft_off_test_open(test, soft_off_two_types_aml, (uint32_t) sizeof(soft_off_two_types_aml)))
            return;
        soft_off_test_fadt.general_purpose_event_blocks[1] = soft_off_test_port(blocks[block], 32u);
        kernel_test_check(
            test, soft_off_test_run() == SOFT_OFF_TEST_OUTCOME(STILL_RUNNING) && soft_off_test_write_count() == 18u,
            "everything is written but the four bytes of GPE1_BLK");
        soft_off_test_close(test);
    }
}

/**
 * @brief A platform whose namespace could not be opened, or was never, is left alone.
 */
KERNEL_TEST(a_platform_without_a_namespace_is_left_alone)
{
    static const uint8_t no_code[1] = {0u};

    if (!soft_off_test_open(test, no_code, 0u))
        return;
    soft_off_test_close(test);

    soft_off_test_host.refuses_commits = true;
    kernel_test_check(test,
                      !advanced_configuration_and_power_interface_machine_language_open(
                          &soft_off_test_load, &soft_off_test_host.host, MADE_UP_MAX_NODES, MADE_UP_MAX_ARENA_BYTES),
                      "a host without memory opens no namespace");
    soft_off_test_check_left_alone(test, "nothing is written after a failed open");
    advanced_configuration_and_power_interface_machine_language_close(&soft_off_test_load);

    memset(&soft_off_test_load, 0, sizeof(soft_off_test_load));
    soft_off_test_check_left_alone(test, "nothing is written without an open");
    advanced_configuration_and_power_interface_simulated_host_close(&soft_off_test_host);
}

/**
 * @brief A `\_PTS` that fails is logged, and the machine is turned off all the same, as Linux does.
 */
KERNEL_TEST(a_prepare_method_that_fails_does_not_keep_the_machine_on)
{
    if (!soft_off_test_open(test, soft_off_prepare_fails_aml, (uint32_t) sizeof(soft_off_prepare_fails_aml)))
        return;
    kernel_test_check(test, soft_off_test_run() == SOFT_OFF_TEST_OUTCOME(STILL_RUNNING), "the registers are written");
    kernel_test_check(test,
                      soft_off_test_host.log_count == 1u &&
                          soft_off_test_host.log_lines[0].level == ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_LOG_ERROR,
                      "the failure of _PTS is logged");
    kernel_test_check(test, soft_off_test_write(SOFT_OFF_TEST_PM1A_CONTROL, 2u, 0x3403u) != SOFT_OFF_TEST_NOT_LOGGED,
                      "PM1a_CNT gets its type and SLP_EN");
    soft_off_test_close(test);
}
