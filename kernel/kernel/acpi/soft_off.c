#include <kernel/acpi/soft_off.h>

#include <stddef.h>

#define SOFT_OFF_OUTCOME(name) ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SOFT_OFF_##name
#define SOFT_OFF_VALUE(kind)   ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_VALUE_##kind
#define SOFT_OFF_STATUS_OK     ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_STATUS_OK
#define SOFT_OFF_ROOT          ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_ROOT
#define SOFT_OFF_STATE         5u        /**< The sleeping state `\_TTS` and `\_PTS` are given: S5. */
#define SOFT_OFF_ATTEMPTS      2u        /**< Writes of SLP_EN, as ACPICA makes for S5. */
#define SOFT_OFF_MICROSECONDS  10000000u /**< What each is given: some chipsets read the register that slowly. */

/**
 * @name The PM1 registers (ACPI 6.6 §4.8.3.1.1, §4.8.3.2.1)
 * @{
 */
#define SOFT_OFF_CONTROL_BYTES      2u      /**< The bytes of PM1_CNT. */
#define SOFT_OFF_CONTROL_TYPE       0x1C00u /**< SLP_TYPx. */
#define SOFT_OFF_CONTROL_TYPE_SHIFT 10u     /**< Its first bit. */
#define SOFT_OFF_CONTROL_ENABLE     0x2000u /**< SLP_EN. */
#define SOFT_OFF_EVENT_STATUS                                                                                          \
    0xC731u /**< PM1_STS: TMR_STS, BM_STS, GBL_STS, PWRBTN_STS, SLPBTN_STS, RTC_STS, PCIEXP_WAKE_STS and WAK_STS. */
/** @} */

/**
 * @name The sleep registers of a hardware-reduced platform (ACPI 6.6 §4.8.3.7)
 * @{
 */
#define SOFT_OFF_REGISTER_BYTES      1u    /**< The bytes of each. */
#define SOFT_OFF_REGISTER_TYPE       0x1Cu /**< SLP_TYPx. */
#define SOFT_OFF_REGISTER_TYPE_SHIFT 2u    /**< Its first bit. */
#define SOFT_OFF_REGISTER_ENABLE     0x20u /**< SLP_EN. */
#define SOFT_OFF_REGISTER_WAKE       0x80u /**< WAK_STS, which a 1 clears. */
/** @} */

typedef AdvancedConfigurationAndPowerInterfaceHost_t SoftOffHost_t;
typedef AdvancedConfigurationAndPowerInterfaceMachineLanguageLoad_t SoftOffLoad_t;
typedef AdvancedConfigurationAndPowerInterfaceMachineLanguageValue_t SoftOffValue_t;
typedef AdvancedConfigurationAndPowerInterfaceFixedDescription_t SoftOffFixedDescription_t;
typedef AdvancedConfigurationAndPowerInterfaceGenericAddress_t SoftOffRegister_t;

static const char *const soft_off_outcome_names[] = {"unreachable", "no-type", "still-running"};

/**
 * @brief The object the root holds under @p name, four characters, or 0.
 */
static uint32_t soft_off_object(SoftOffLoad_t *load, const char *name)
{
    return advanced_configuration_and_power_interface_machine_language_namespace_find_object(
        &load->space, SOFT_OFF_ROOT,
        advanced_configuration_and_power_interface_machine_language_name_segment((const uint8_t *) name, 0u));
}

/**
 * @brief Runs the method @p name of the root with the state S5, when the platform has it. A failure is logged by the
 *        evaluation.
 */
static void soft_off_tell_firmware(SoftOffLoad_t *load, const char *name)
{
    const SoftOffValue_t state = {.kind = SOFT_OFF_VALUE(INTEGER), .payload = SOFT_OFF_STATE};
    const uint32_t method = soft_off_object(load, name);
    SoftOffValue_t result = {0};

    if (method == 0u)
        return;
    (void) advanced_configuration_and_power_interface_machine_language_evaluate_node(load, method, &state, 1u, &result);
    advanced_configuration_and_power_interface_machine_language_value_release(&load->heap, &load->space, &result);
}

/**
 * @brief Reads element @p element of @p package as an Integer.
 */
static bool soft_off_read_integer(SoftOffLoad_t *load, const SoftOffValue_t *package, uint32_t element,
                                  uint64_t *out_integer)
{
    SoftOffValue_t value = {0};
    const bool read = advanced_configuration_and_power_interface_machine_language_package_element(
                          load, package, element, &value) == SOFT_OFF_STATUS_OK &&
                      value.kind == SOFT_OFF_VALUE(INTEGER);

    if (read)
        *out_integer = value.payload;
    advanced_configuration_and_power_interface_machine_language_value_release(&load->heap, &load->space, &value);
    return read;
}

/**
 * @brief Reads the types a `\_S5` package holds, as ACPICA does: its first two Integers, or the two low bytes of the
 *        only one.
 */
static bool soft_off_read_package(SoftOffLoad_t *load, const SoftOffValue_t *package, uint8_t out_types[2])
{
    uint64_t first = 0u;
    uint64_t second = 0u;

    if (package->kind != SOFT_OFF_VALUE(PACKAGE) || !soft_off_read_integer(load, package, 0u, &first))
        return false;
    if (advanced_configuration_and_power_interface_machine_language_object(&load->heap, package->handle)->length == 1u)
        second = first >> 8u;
    else if (!soft_off_read_integer(load, package, 1u, &second))
        return false;
    out_types[0] = (uint8_t) first;
    out_types[1] = (uint8_t) second;
    return true;
}

/**
 * @brief Evaluates `\_S5` for the types of PM1a_CNT and PM1b_CNT.
 */
static bool soft_off_read_types(SoftOffLoad_t *load, uint8_t out_types[2])
{
    const uint32_t object = soft_off_object(load, "_S5_");
    SoftOffValue_t package = {0};
    const bool read = object != 0u &&
                      advanced_configuration_and_power_interface_machine_language_evaluate_node(
                          load, object, NULL, 0u, &package) == SOFT_OFF_STATUS_OK &&
                      soft_off_read_package(load, &package, out_types);

    advanced_configuration_and_power_interface_machine_language_value_release(&load->heap, &load->space, &package);
    return read;
}

/**
 * @brief Finds the ports of PM1a_CNT and PM1b_CNT, the latter 0 on a platform without one.
 *
 * @return false when PM1a_CNT is absent, or when either is no port or a protected one.
 */
static bool soft_off_locate_control(const SoftOffFixedDescription_t *fadt, uint16_t out_ports[2])
{
    advanced_configuration_and_power_interface_power_management_control_ports(fadt, out_ports);
    if (out_ports[0] == 0u)
        return false;
    for (uint32_t index = 0u; index < 2u; ++index)
        if ((out_ports[index] == 0u && fadt->power_management_control_blocks[index].address != 0u) ||
            advanced_configuration_and_power_interface_port_is_protected(out_ports[index]))
            return false;
    return true;
}

/**
 * @brief Whether a sleep register of a hardware-reduced platform is a port that is not protected, or memory the host
 *        maps.
 */
static bool soft_off_reaches_register(const SoftOffHost_t *host, const SoftOffRegister_t *reg)
{
    const uint16_t port = advanced_configuration_and_power_interface_input_output_port(reg, SOFT_OFF_REGISTER_BYTES);

    if (port != 0u)
        return !advanced_configuration_and_power_interface_port_is_protected(port);
    if (reg->space != ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SPACE_SYSTEM_MEMORY || reg->address == 0u)
        return false;

    void *address = host->map_device(host->context, reg->address, SOFT_OFF_REGISTER_BYTES);

    if (address == NULL)
        return false;
    host->unmap_device(host->context, address, SOFT_OFF_REGISTER_BYTES);
    return true;
}

/**
 * @brief Writes a sleep register soft_off_reaches_register found.
 */
static void soft_off_write_register(const SoftOffHost_t *host, const SoftOffRegister_t *reg, uint8_t value)
{
    const uint16_t port = advanced_configuration_and_power_interface_input_output_port(reg, SOFT_OFF_REGISTER_BYTES);

    if (port != 0u)
    {
        host->port_write(host->context, port, SOFT_OFF_REGISTER_BYTES, value);
        return;
    }

    void *address = host->map_device(host->context, reg->address, SOFT_OFF_REGISTER_BYTES);

    if (address == NULL)
        return;
    host->write_memory(host->context, address, reg->address, SOFT_OFF_REGISTER_BYTES, value);
    host->unmap_device(host->context, address, SOFT_OFF_REGISTER_BYTES);
}

/**
 * @brief Disables every GPE and clears the status of every event, which would turn the machine on again.
 */
static void soft_off_silence_events(const SoftOffHost_t *host, const SoftOffFixedDescription_t *fadt)
{
    uint16_t status_ports[2] = {0u, 0u};

    advanced_configuration_and_power_interface_silence_general_purpose_events(host, fadt);
    if (advanced_configuration_and_power_interface_power_management_status_ports(fadt, status_ports))
        (void) advanced_configuration_and_power_interface_clear_power_management_status_bits(host, status_ports,
                                                                                             SOFT_OFF_EVENT_STATUS);
}

/**
 * @brief Reads the PM1 control grouping without its type and its write-only bits.
 */
static uint32_t soft_off_read_control(const SoftOffHost_t *host, const uint16_t ports[2])
{
    uint32_t control = 0u;

    for (uint32_t index = 0u; index < 2u; ++index)
        if (ports[index] != 0u)
            control |= host->port_read(host->context, ports[index], SOFT_OFF_CONTROL_BYTES);
    return control & ~(SOFT_OFF_CONTROL_TYPE | ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_CONTROL_WRITE_ONLY);
}

/**
 * @brief Writes PM1a_CNT, then PM1b_CNT: @p control, each register's type, and @p enable.
 */
static void soft_off_write_control(const SoftOffHost_t *host, const uint16_t ports[2], const uint8_t types[2],
                                   uint32_t control, uint32_t enable)
{
    for (uint32_t index = 0u; index < 2u; ++index)
    {
        const uint32_t type = ((uint32_t) types[index] << SOFT_OFF_CONTROL_TYPE_SHIFT) & SOFT_OFF_CONTROL_TYPE;

        if (ports[index] != 0u)
            host->port_write(host->context, ports[index], SOFT_OFF_CONTROL_BYTES, control | type | enable);
    }
}

/**
 * @brief Turns fixed hardware off: the types are written alone first, since some hardware misses a type that comes
 *        with SLP_EN.
 */
static void soft_off_fixed_hardware(const SoftOffHost_t *host, const SoftOffFixedDescription_t *fadt,
                                    const uint16_t ports[2], const uint8_t types[2])
{
    soft_off_silence_events(host, fadt);

    const uint32_t control = soft_off_read_control(host, ports);

    soft_off_write_control(host, ports, types, control, 0u);
    for (uint32_t attempt = 0u; attempt < SOFT_OFF_ATTEMPTS; ++attempt)
    {
        soft_off_write_control(host, ports, types, control, SOFT_OFF_CONTROL_ENABLE);
        (void) host->stall_microseconds(host->context, SOFT_OFF_MICROSECONDS);
    }
}

/**
 * @brief Turns a hardware-reduced platform off, whose one register takes the first type.
 */
static void soft_off_reduced_hardware(const SoftOffHost_t *host, const SoftOffFixedDescription_t *fadt, uint8_t type)
{
    const uint32_t control = (((uint32_t) type << SOFT_OFF_REGISTER_TYPE_SHIFT) & SOFT_OFF_REGISTER_TYPE);

    soft_off_write_register(host, &fadt->sleep_status_register, SOFT_OFF_REGISTER_WAKE);
    for (uint32_t attempt = 0u; attempt < SOFT_OFF_ATTEMPTS; ++attempt)
    {
        soft_off_write_register(host, &fadt->sleep_control_register, (uint8_t) (control | SOFT_OFF_REGISTER_ENABLE));
        (void) host->stall_microseconds(host->context, SOFT_OFF_MICROSECONDS);
    }
}

AdvancedConfigurationAndPowerInterfaceSoftOffOutcome_t
advanced_configuration_and_power_interface_soft_off(SoftOffLoad_t *load, const SoftOffFixedDescription_t *fadt)
{
    const SoftOffHost_t *host = load->space.host;
    uint16_t ports[2] = {0u, 0u};
    uint8_t types[2] = {0u, 0u};

    if (!fadt->present || load->space.node_count <= SOFT_OFF_ROOT)
        return SOFT_OFF_OUTCOME(UNREACHABLE);
    if (fadt->hardware_reduced ? !soft_off_reaches_register(host, &fadt->sleep_control_register) ||
                                     !soft_off_reaches_register(host, &fadt->sleep_status_register) :
                                 !soft_off_locate_control(fadt, ports))
        return SOFT_OFF_OUTCOME(UNREACHABLE);
    if (!soft_off_read_types(load, types))
        return SOFT_OFF_OUTCOME(NO_TYPE);

    soft_off_tell_firmware(load, "_TTS");
    soft_off_tell_firmware(load, "_PTS");
    if (fadt->hardware_reduced)
        soft_off_reduced_hardware(host, fadt, types[0]);
    else
        soft_off_fixed_hardware(host, fadt, ports, types);
    return SOFT_OFF_OUTCOME(STILL_RUNNING);
}

const char *advanced_configuration_and_power_interface_soft_off_outcome_name(uint8_t outcome)
{
    if (outcome >= sizeof(soft_off_outcome_names) / sizeof(soft_off_outcome_names[0]))
        return "unknown";
    return soft_off_outcome_names[outcome];
}
