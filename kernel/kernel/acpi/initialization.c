#include <kernel/acpi/initialization.h>
#include <kernel/acpi/interrupt_routing.h>
#include <kernel/acpi/processor_idle.h>

#include <string.h>

#define INITIALIZATION_OK          ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_STATUS_OK
#define INITIALIZATION_ROOT        ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_ROOT
#define INITIALIZATION_NODE(type)  ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_NODE_##type
#define INITIALIZATION_HOLDS       ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_NODE_HOLDS_INITIALIZATION
#define INITIALIZATION_CAPABLE     ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_NODE_HOLDS_CAPABILITIES
#define INITIALIZATION_ABSENT      ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_NODE_ABSENT
#define INITIALIZATION_WALKED      ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_NODE_WALKED
#define INITIALIZATION_PRESENT     0x01u /**< _STA bit 0: the device is present. */
#define INITIALIZATION_ENABLED     0x02u /**< _STA bit 1: the device is enabled and decodes its resources. */
#define INITIALIZATION_FUNCTIONING 0x08u /**< _STA bit 3: the device works. */
#define INITIALIZATION_NO_STATUS   0x0Fu /**< What a device without _STA reads as (ACPI 6.6 §6.3.7). */
#define INITIALIZATION_CONNECT     1u    /**< _REG's Arg1: the space's handler is connected. */

#define INITIALIZATION_VALUE(kind)      ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_VALUE_##kind
#define INITIALIZATION_PLATFORM(answer) ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_PLATFORM_CAPABILITIES_##answer
#define INITIALIZATION_MODEL(model)     ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_INTERRUPT_MODEL_##model

#define INITIALIZATION_REVISION        1u     /**< The revision of every capabilities buffer the sequence passes. */
#define INITIALIZATION_QUERY           0x01u  /**< _OSC DWORD 1 bit 0: the call only asks what is granted. */
#define INITIALIZATION_REFUSED         0x0Eu  /**< _OSC DWORD 1 bits 1 to 3: failed, UUID or revision unknown. */
#define INITIALIZATION_PLATFORM_CLAIMS 0x00u  /**< The DWORD 2 bits \_SB._OSC claims: none (§3.8 step 6). */
#define INITIALIZATION_C_STATES        0x18u  /**< Intel's bits 3 and 4: independent C1, P and T, and C2 and C3. */
#define INITIALIZATION_MONITOR_WAIT    0x300u /**< Intel's bits 8 and 9: MWAIT for C1, and for C2 and C3. */

#if defined(LPL_KERNEL_ENABLE_SMOKE_TESTS)
#    define INITIALIZATION_SKIPS_BODIES false /**< A debug kernel decodes every method body at load (§3.6). */
#else
#    define INITIALIZATION_SKIPS_BODIES true /**< A release kernel decodes none (O2, §3.6). */
#endif

typedef AdvancedConfigurationAndPowerInterfaceMachineLanguageStatus_t InitializationStatus_t;
typedef AdvancedConfigurationAndPowerInterfaceMachineLanguageLoad_t InitializationLoad_t;
typedef AdvancedConfigurationAndPowerInterfaceMachineLanguageNode_t InitializationNode_t;
typedef AdvancedConfigurationAndPowerInterfaceMachineLanguageValue_t InitializationValue_t;
typedef AdvancedConfigurationAndPowerInterfaceInitialization_t Initialization_t;
typedef AdvancedConfigurationAndPowerInterfaceInitializationMachine_t InitializationMachine_t;
typedef AdvancedConfigurationAndPowerInterfaceProcessorIdleTable_t InitializationIdle_t;
typedef AdvancedConfigurationAndPowerInterfaceInterruptRoutingTable_t InitializationRouting_t;

static InitializationLoad_t initialization_boot_load;
static Initialization_t initialization_boot;
static InitializationIdle_t initialization_boot_idle;
static InitializationRouting_t initialization_boot_routing;

/**
 * @brief The platform-wide _OSC's UUID, 0811B06E-4A27-44F9-8D60-3CBBC22E7B48, as ToUUID lays it out.
 */
static const uint8_t initialization_platform_uuid[16] = {0x6E, 0xB0, 0x11, 0x08, 0x27, 0x4A, 0xF9, 0x44,
                                                         0x8D, 0x60, 0x3C, 0xBB, 0xC2, 0x2E, 0x7B, 0x48};

/**
 * @brief Intel's processor _OSC UUID, 4077A616-290C-47BE-9EBD-D87058713953, as ToUUID lays it out.
 */
static const uint8_t initialization_processor_uuid[16] = {0x16, 0xA6, 0x77, 0x40, 0x0C, 0x29, 0xBE, 0x47,
                                                          0x9E, 0xBD, 0xD8, 0x70, 0x58, 0x71, 0x39, 0x53};

/**
 * @brief The four characters of a NameSeg as an integer, as the namespace keys it.
 */
static uint32_t initialization_name(const char *characters)
{
    return advanced_configuration_and_power_interface_machine_language_name_segment((const uint8_t *) characters, 0u);
}

/**
 * @brief The node of the load's namespace at @p index.
 */
static InitializationNode_t *initialization_node(const InitializationLoad_t *load, uint32_t index)
{
    return advanced_configuration_and_power_interface_machine_language_namespace_node(&load->space, index);
}

/**
 * @brief The object the child of @p scope named @p name holds, or 0.
 */
static uint32_t initialization_object(InitializationLoad_t *load, uint32_t scope, const char *name)
{
    return advanced_configuration_and_power_interface_machine_language_namespace_find_object(&load->space, scope,
                                                                                             initialization_name(name));
}

/**
 * @brief The node after @p index in a depth-first walk in declaration order of the subtree of @p top,
 *        its children skipped unless @p descend holds; 0 once the walk is back at @p top.
 */
static uint32_t initialization_next_below(const InitializationLoad_t *load, uint32_t top, uint32_t index, bool descend)
{
    if (descend && initialization_node(load, index)->first_child != 0u)
        return initialization_node(load, index)->first_child;
    while (index != top && initialization_node(load, index)->next_sibling == 0u)
        index = initialization_node(load, index)->parent;
    return (index == top) ? 0u : initialization_node(load, index)->next_sibling;
}

/**
 * @brief The node after @p index in a depth-first walk in declaration order, its children skipped
 *        unless @p descend holds; 0 once the walk is back at the root.
 */
static uint32_t initialization_next(const InitializationLoad_t *load, uint32_t index, bool descend)
{
    return advanced_configuration_and_power_interface_machine_language_namespace_next(&load->space, index, descend);
}

/**
 * @brief Counts a failed evaluation of @p object under its status, the first one named.
 */
static void initialization_count_failure(Initialization_t *initialization, uint32_t object,
                                         InitializationStatus_t status)
{
    if (initialization->first_failure_node == 0u)
    {
        initialization->first_failure_node = object;
        initialization->first_failure = (uint8_t) status;
    }
    ++initialization->statuses[status];
}

/**
 * @brief Evaluates @p object with @p arguments and gives back its status, its result released.
 */
static InitializationStatus_t initialization_evaluate(InitializationLoad_t *load, uint32_t object,
                                                      const InitializationValue_t *arguments, uint32_t argument_count)
{
    InitializationValue_t result;
    const InitializationStatus_t status = advanced_configuration_and_power_interface_machine_language_evaluate_node(
        load, object, arguments, argument_count, &result);

    advanced_configuration_and_power_interface_machine_language_value_release(&load->heap, &load->space, &result);
    return status;
}

/**
 * @brief Runs the _INI of @p scope when it has one, counted.
 */
static void initialization_run_ini(InitializationLoad_t *load, Initialization_t *initialization, uint32_t scope)
{
    const uint32_t method = initialization_object(load, scope, "_INI");

    if (method == 0u)
        return;
    ++initialization->initializations;

    const InitializationStatus_t status = initialization_evaluate(load, method, NULL, 0u);

    if (status == INITIALIZATION_OK)
        return;
    ++initialization->initialization_failed;
    initialization_count_failure(initialization, method, status);
}

/**
 * @brief Whether a sibling declared before @p region holds a PCI_Config region its scope's _REG
 *        registers: that scope has registered already.
 */
static bool initialization_scope_registered(InitializationLoad_t *load, uint32_t region)
{
    for (uint32_t sibling = initialization_node(load, initialization_node(load, region)->parent)->first_child;
         sibling != region; sibling = initialization_node(load, sibling)->next_sibling)
        if (advanced_configuration_and_power_interface_machine_language_peripheral_component_interconnect_registration(
                load, sibling) != 0u)
            return true;
    return false;
}

/**
 * @brief Runs _REG (PCI_Config, 1) once in every scope that declares a PCI_Config region and holds a
 *        _REG, at its first such region in declaration order (§3.8 step 3), the regions of a table past
 *        the first @p covered apart, then lets the regions methods create register at once.
 */
static void initialization_register(InitializationLoad_t *load, Initialization_t *initialization, uint32_t covered)
{
    const InitializationValue_t arguments[2] = {
        {.kind = ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_VALUE_INTEGER,
         .payload =
             ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_PERIPHERAL_COMPONENT_INTERCONNECT_CONFIGURATION},
        {.kind = ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_VALUE_INTEGER,
         .payload = INITIALIZATION_CONNECT                                                                              },
    };

    for (uint32_t index = initialization_next(load, INITIALIZATION_ROOT, true); index != 0u;
         index = initialization_next(load, index, true))
    {
        const uint32_t method =
            advanced_configuration_and_power_interface_machine_language_peripheral_component_interconnect_registration(
                load, index);

        if (method == 0u || initialization_node(load, index)->owner > covered ||
            initialization_scope_registered(load, index))
            continue;
        ++initialization->registrations;

        const InitializationStatus_t status = initialization_evaluate(load, method, arguments, 2u);

        if (status != INITIALIZATION_OK)
        {
            ++initialization->region_registration_failed;
            initialization_count_failure(initialization, method, status);
        }
    }
    advanced_configuration_and_power_interface_machine_language_peripheral_component_interconnect_registered(load);
}

/**
 * @brief Gives @p index and every node above it the node flag @p flag.
 */
static void initialization_mark(InitializationLoad_t *load, uint32_t index, uint8_t flag)
{
    for (; index != 0u && (initialization_node(load, index)->flags & flag) == 0u;
         index = initialization_node(load, index)->parent)
        initialization_node(load, index)->flags |= flag;
}

/**
 * @brief Whether @p index has an _OSC or a _PDC.
 */
static bool initialization_holds_capabilities(InitializationLoad_t *load, uint32_t index)
{
    return initialization_object(load, index, "_OSC") != 0u || initialization_object(load, index, "_PDC") != 0u;
}

/**
 * @brief Whether the pre-pass marked @p index as a device or processor with an _OSC or a _PDC, or one
 *        above such a node.
 */
static bool initialization_capable(const InitializationLoad_t *load, uint32_t index)
{
    return (initialization_node(load, index)->flags & INITIALIZATION_CAPABLE) != 0u;
}

/**
 * @brief The pre-pass of steps 4 and 7, as ACPICA's AcpiNsFindIniMethods: marks every device, processor
 *        and thermal zone that holds an _INI, and every device and processor with an _OSC or a _PDC, each
 *        with every node above it, and counts them.
 */
static void initialization_find_initializations(InitializationLoad_t *load, Initialization_t *initialization)
{
    for (uint32_t index = initialization_next(load, INITIALIZATION_ROOT, true); index != 0u;
         index = initialization_next(load, index, true))
    {
        const InitializationNode_t *node = initialization_node(load, index);

        if (!advanced_configuration_and_power_interface_machine_language_namespace_is_device_object(node->type))
            continue;
        ++initialization->devices;
        if (initialization_object(load, index, "_INI") != 0u)
            initialization_mark(load, index, INITIALIZATION_HOLDS);
        if (node->type != INITIALIZATION_NODE(THERMAL_ZONE) && initialization_holds_capabilities(load, index))
            initialization_mark(load, index, INITIALIZATION_CAPABLE);
    }
}

/**
 * @brief Whether a _STA result is one ACPI 6.6 §6.3.7 declares invalid: not present but enabled, or
 *        present, not enabled and functioning.
 */
static bool initialization_status_invalid(uint64_t status)
{
    return (status & (INITIALIZATION_PRESENT | INITIALIZATION_ENABLED)) == INITIALIZATION_ENABLED ||
           (status & (INITIALIZATION_PRESENT | INITIALIZATION_ENABLED | INITIALIZATION_FUNCTIONING)) ==
               (INITIALIZATION_PRESENT | INITIALIZATION_FUNCTIONING);
}

/**
 * @brief Reads a device's _STA into @p out_status: 0x0F without one, a String or a Buffer converted as
 *        an operand is (§5.2); a result ACPI 6.6 §6.3.7 calls invalid is counted and kept as it is.
 *
 * @return false when its evaluation failed or gave no Integer, String or Buffer, counted.
 */
static InitializationStatus_t initialization_read_status(InitializationLoad_t *load, Initialization_t *initialization,
                                                         uint32_t device, uint64_t *out_status)
{
    const uint32_t object = initialization_object(load, device, "_STA");
    InitializationValue_t result;
    bool forbidden = false;

    *out_status = INITIALIZATION_NO_STATUS;
    if (object == 0u)
        return INITIALIZATION_OK;
    ++initialization->status_evaluations;

    InitializationStatus_t status =
        advanced_configuration_and_power_interface_machine_language_evaluate_node(load, object, NULL, 0u, &result);

    if (status == INITIALIZATION_OK)
        status = advanced_configuration_and_power_interface_machine_language_value_to_integer(
            &load->heap, &result, (load->integer_bits == 32u) ? 32u : 64u, out_status, &forbidden);
    load->evaluation.forbidden_conversions += forbidden ? 1u : 0u;
    advanced_configuration_and_power_interface_machine_language_value_release(&load->heap, &load->space, &result);
    if (status != INITIALIZATION_OK)
    {
        ++initialization->status_failed;
        initialization_count_failure(initialization, object, status);
        return status;
    }
    if (initialization_status_invalid(*out_status))
        ++initialization->status_invalid;
    return INITIALIZATION_OK;
}

/**
 * @brief Whether a node is \_SB_, whose _INI step 2 has run already.
 */
static bool initialization_is_system_bus(const InitializationLoad_t *load, uint32_t index)
{
    const InitializationNode_t *node = initialization_node(load, index);

    return node->parent == INITIALIZATION_ROOT && node->name == initialization_name("_SB_");
}

/**
 * @brief Applies step 4's rule to one device, processor or thermal zone, marked walked (§3.8 step 4): its
 *        _STA read, present, its _INI runs, but for \_SB_'s; neither present nor functioning, it is marked
 *        absent; its _STA failing, no _INI runs.
 *
 * @return Whether the walk descends into its children: all but an absent device.
 */
static bool initialization_decide_device(InitializationLoad_t *load, Initialization_t *initialization, uint32_t device)
{
    uint64_t status = 0u;

    initialization_node(load, device)->flags |= INITIALIZATION_WALKED;
    if (initialization_read_status(load, initialization, device, &status) != INITIALIZATION_OK)
        return true;
    if ((status & (INITIALIZATION_PRESENT | INITIALIZATION_FUNCTIONING)) == 0u)
    {
        initialization_node(load, device)->flags |= INITIALIZATION_ABSENT;
        return false;
    }
    if ((status & INITIALIZATION_PRESENT) == 0u)
        return true;
    if (!initialization_is_system_bus(load, device))
        initialization_run_ini(load, initialization, device);
    return true;
}

/**
 * @brief Initialises one device, processor or thermal zone (§3.8 step 4), as initialization_decide_device
 *        does; a subtree without _INI is not walked. A device a walk has decided already, which a late walk
 *        reaches again, keeps that decision: its _STA is not read again, and no _INI runs twice (§3.8).
 *
 * @return Whether the walk descends into its children.
 */
static bool initialization_initialize_device(InitializationLoad_t *load, Initialization_t *initialization,
                                             uint32_t device)
{
    if ((initialization_node(load, device)->flags & INITIALIZATION_HOLDS) == 0u)
        return false;
    if ((initialization_node(load, device)->flags & INITIALIZATION_WALKED) != 0u)
        return (initialization_node(load, device)->flags & INITIALIZATION_ABSENT) == 0u;
    return initialization_decide_device(load, initialization, device);
}

/**
 * @brief Whether @p index was declared by a table past the first @p first, which Load or LoadTable
 *        added, and no later than the first @p last.
 */
static bool initialization_is_late(const InitializationLoad_t *load, uint32_t index, uint32_t first, uint32_t last)
{
    const uint16_t owner = initialization_node(load, index)->owner;

    return owner > first && owner <= last;
}

/**
 * @brief Marks what the tables past the first @p first, up to the first @p last, declare, as the pre-pass
 *        marks the static tables: each device, processor and thermal zone they declare, counted, and the
 *        device or processor their _INI, _OSC or _PDC is declared in; tells whether they declare a
 *        PCI_Config region with a _REG in its scope, a device that roots one of their subtrees, and a device or
 *        processor of theirs that holds an _OSC or a _PDC, or one they give an _OSC or a _PDC.
 */
static void initialization_mark_late(InitializationLoad_t *load, Initialization_t *initialization, uint32_t first,
                                     uint32_t last, bool *out_regions, bool *out_devices, bool *out_capabilities)
{
    for (uint32_t index = initialization_next(load, INITIALIZATION_ROOT, true); index != 0u;
         index = initialization_next(load, index, true))
    {
        const InitializationNode_t *node = initialization_node(load, index);
        const uint32_t parent = node->parent;

        if (!initialization_is_late(load, index, first, last))
            continue;
        if (advanced_configuration_and_power_interface_machine_language_namespace_is_device_object(node->type))
        {
            ++initialization->devices;
            if (initialization_object(load, index, "_INI") != 0u)
                initialization_mark(load, index, INITIALIZATION_HOLDS);
            if (node->type != INITIALIZATION_NODE(THERMAL_ZONE) && initialization_holds_capabilities(load, index))
            {
                initialization_mark(load, index, INITIALIZATION_CAPABLE);
                *out_capabilities = true;
            }
            *out_devices |= !advanced_configuration_and_power_interface_machine_language_namespace_is_device_object(
                                initialization_node(load, parent)->type) ||
                            !initialization_is_late(load, parent, first, last);
            continue;
        }
        *out_regions |=
            advanced_configuration_and_power_interface_machine_language_peripheral_component_interconnect_registration(
                load, index) != 0u;
        if (!advanced_configuration_and_power_interface_machine_language_namespace_is_device_object(
                initialization_node(load, parent)->type))
            continue;
        if (node->name == initialization_name("_INI"))
            initialization_mark(load, parent, INITIALIZATION_HOLDS);
        if ((node->name == initialization_name("_OSC") || node->name == initialization_name("_PDC")) &&
            initialization_node(load, parent)->type != INITIALIZATION_NODE(THERMAL_ZONE))
        {
            initialization_mark(load, parent, INITIALIZATION_CAPABLE);
            *out_capabilities = true;
        }
    }
}

/**
 * @brief Runs _REG (PCI_Config, 1) in each scope of a PCI_Config region the tables past the first
 *        @p first, up to the first @p last, declare, once per scope, as step 3 does (§3.8).
 */
static void initialization_register_late(InitializationLoad_t *load, Initialization_t *initialization, uint32_t first,
                                         uint32_t last)
{
    const InitializationValue_t arguments[2] = {
        {.kind = ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_VALUE_INTEGER,
         .payload =
             ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_PERIPHERAL_COMPONENT_INTERCONNECT_CONFIGURATION},
        {.kind = ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_VALUE_INTEGER,
         .payload = INITIALIZATION_CONNECT                                                                              },
    };

    for (uint32_t index = initialization_next(load, INITIALIZATION_ROOT, true); index != 0u;
         index = initialization_next(load, index, true))
    {
        const uint32_t method =
            advanced_configuration_and_power_interface_machine_language_peripheral_component_interconnect_registration(
                load, index);

        if (method == 0u || !initialization_is_late(load, index, first, last) ||
            initialization_scope_registered(load, index))
            continue;
        ++initialization->registrations;

        const InitializationStatus_t status = initialization_evaluate(load, method, arguments, 2u);

        if (status != INITIALIZATION_OK)
        {
            ++initialization->region_registration_failed;
            initialization_count_failure(initialization, method, status);
        }
    }
}

/**
 * @brief Whether a device above @p index was found neither present nor functioning: step 4 left its
 *        subtree alone.
 */
static bool initialization_under_absent(const InitializationLoad_t *load, uint32_t index)
{
    for (index = initialization_node(load, index)->parent; index != 0u;
         index = initialization_node(load, index)->parent)
        if ((initialization_node(load, index)->flags & INITIALIZATION_ABSENT) != 0u)
            return true;
    return false;
}

/**
 * @brief Whether @p index lies below @p above.
 */
static bool initialization_is_below(const InitializationLoad_t *load, uint32_t index, uint32_t above)
{
    for (index = initialization_node(load, index)->parent; index != 0u;
         index = initialization_node(load, index)->parent)
        if (index == above)
            return true;
    return false;
}

/**
 * @brief Whether the walk of step 4 or step 7, at @p walking, still reaches @p index, which a table loaded
 *        meanwhile declares: @p walking itself, below it, or below a node the walk has not reached yet under
 *        the lowest node above both; never a node above @p walking, which the walk has passed, nor any when
 *        @p walking is 0, which the late initialisation passes once no walk runs. A @p walking step 4 does not
 *        descend into is absent, which initialization_under_absent tells first; step 7's @p walking is a node
 *        the pre-pass marked, which it descends into.
 */
static bool initialization_reached_later(const InitializationLoad_t *load, uint32_t index, uint32_t walking)
{
    uint32_t branch = walking;

    if (walking == 0u || initialization_is_below(load, walking, index))
        return false;
    if (initialization_is_below(load, index, walking))
        return true;
    while (!initialization_is_below(load, index, initialization_node(load, branch)->parent))
        branch = initialization_node(load, branch)->parent;

    const uint32_t common = initialization_node(load, branch)->parent;
    uint32_t other = index;

    while (initialization_node(load, other)->parent != common)
        other = initialization_node(load, other)->parent;
    for (uint32_t child = initialization_node(load, common)->first_child; child != 0u;
         child = initialization_node(load, child)->next_sibling)
        if (child == branch || child == other)
            return child == branch;
    return false;
}

/**
 * @brief The highest device above @p index whose presence no walk decided, or 0.
 */
static uint32_t initialization_highest_unwalked(const InitializationLoad_t *load, uint32_t index)
{
    uint32_t highest = 0u;

    for (index = initialization_node(load, index)->parent; index != 0u;
         index = initialization_node(load, index)->parent)
        if (advanced_configuration_and_power_interface_machine_language_namespace_is_device_object(
                initialization_node(load, index)->type) &&
            (initialization_node(load, index)->flags & INITIALIZATION_WALKED) == 0u)
            highest = index;
    return highest;
}

/**
 * @brief Decides, from the top down, the devices above @p index whose _STA step 4 did not read, the
 *        subtrees it skipped, under step 4's rule (initialization_decide_device): one present runs the
 *        _INI a table loaded since gave it; one neither present nor functioning is marked absent; one whose
 *        _STA fails is walked into, counted.
 *
 * @return Whether none of them is absent.
 */
static bool initialization_decide_above(InitializationLoad_t *load, Initialization_t *initialization, uint32_t index)
{
    for (uint32_t device = initialization_highest_unwalked(load, index); device != 0u;
         device = initialization_highest_unwalked(load, index))
        if (!initialization_decide_device(load, initialization, device))
            return false;
    return true;
}

/**
 * @brief Walks, as step 4 does, each device subtree the tables past the first @p first, up to the
 *        first @p last, declare that step 4, at @p walking, no longer reaches: from each device of theirs
 *        whose parent is not one of theirs, a device above @p walking included, once the devices above it
 *        step 4 skipped are found present or functioning, unless a device above it is absent, up to the
 *        nodes step 4 still reaches: @p walking, what lies below it and what follows it (§3.8). Step 4
 *        initialises those, and the other devices of these tables, when it reaches them.
 */
static void initialization_walk_late(InitializationLoad_t *load, Initialization_t *initialization, uint32_t first,
                                     uint32_t last, uint32_t walking)
{
    for (uint32_t top = initialization_next(load, INITIALIZATION_ROOT, true); top != 0u;
         top = initialization_next(load, top, true))
    {
        const InitializationNode_t *node = initialization_node(load, top);

        if (!advanced_configuration_and_power_interface_machine_language_namespace_is_device_object(node->type) ||
            !initialization_is_late(load, top, first, last) ||
            (advanced_configuration_and_power_interface_machine_language_namespace_is_device_object(
                 initialization_node(load, node->parent)->type) &&
             initialization_is_late(load, node->parent, first, last)) ||
            initialization_under_absent(load, top) || initialization_reached_later(load, top, walking) ||
            !initialization_decide_above(load, initialization, top))
            continue;
        for (uint32_t index = top; index != 0u && !initialization_reached_later(load, index, walking);)
        {
            const bool below = !advanced_configuration_and_power_interface_machine_language_namespace_is_device_object(
                                   initialization_node(load, index)->type) ||
                               initialization_initialize_device(load, initialization, index);

            index = initialization_next_below(load, top, index, below);
        }
    }
}

/**
 * @brief Runs the late initialisation of the tables Load and LoadTable added since the last one, until
 *        none is left (§3.8): marks what they declare, runs the _REG of step 3 in their scopes, then
 *        walks as step 4 does their device subtrees that step 4, at @p walking, no longer reaches; counted
 *        when it evaluates anything. Before step 3, while initialization->tables is 0, nothing runs: steps
 *        3 and 4 initialise them.
 *
 * @return Whether those tables declared a device or processor that holds an _OSC or a _PDC, or gave one an _OSC or
 *         a _PDC, which only step 7's walk or the pass behind it gives capabilities to.
 */
static bool initialization_settle(InitializationLoad_t *load, Initialization_t *initialization, uint32_t walking)
{
    bool capabilities = false;

    while (initialization->tables != 0u && initialization->tables < load->table_count)
    {
        const uint32_t first = initialization->tables;
        const uint32_t last = load->table_count;
        const uint32_t evaluations =
            initialization->registrations + initialization->status_evaluations + initialization->initializations;
        bool regions = false;
        bool devices = false;

        initialization->tables = last;
        initialization_mark_late(load, initialization, first, last, &regions, &devices, &capabilities);
        if (regions)
            initialization_register_late(load, initialization, first, last);
        if (devices)
            initialization_walk_late(load, initialization, first, last, walking);
        if (initialization->registrations + initialization->status_evaluations + initialization->initializations !=
            evaluations)
            ++initialization->late_initializations;
    }
    return capabilities;
}

/**
 * @brief Walks the devices, processors and thermal zones in declaration order, children after their
 *        parent (§3.8 step 4), the devices of the tables Load and LoadTable add meanwhile among them; the
 *        late initialisation of such a table, once the evaluation that loaded it returns, walks the devices
 *        the walk has gone past.
 */
static void initialization_walk(InitializationLoad_t *load, Initialization_t *initialization)
{
    uint32_t index = initialization_next(load, INITIALIZATION_ROOT, true);

    while (index != 0u)
    {
        bool descend = true;

        if (advanced_configuration_and_power_interface_machine_language_namespace_is_device_object(
                initialization_node(load, index)->type))
        {
            descend = initialization_initialize_device(load, initialization, index);
            if (load->table_count != initialization->tables)
                initialization_settle(load, initialization, index);
        }
        index = initialization_next(load, index, descend);
    }
}

/**
 * @brief Step 5 of §3.8: calls \_PIC (1) when PCI interrupts go through an I/O APIC, its failure counted under its
 *        status; leaves it uncalled in the PIC model, and counts that.
 */
static void initialization_tell_interrupt_model(InitializationLoad_t *load, Initialization_t *initialization,
                                                const InitializationMachine_t *machine)
{
    const uint32_t method = initialization_object(load, INITIALIZATION_ROOT, "_PIC");
    const InitializationValue_t model = {.kind = INITIALIZATION_VALUE(INTEGER), .payload = INITIALIZATION_MODEL(APIC)};

    if (method == 0u)
        return;
    if (machine->interrupt_model != INITIALIZATION_MODEL(APIC))
    {
        initialization->pic_mode_deferred = 1u;
        return;
    }

    const InitializationStatus_t status = initialization_evaluate(load, method, &model, 1u);

    if (status == INITIALIZATION_OK)
    {
        initialization->pic_mode_told = 1u;
        return;
    }
    initialization->pic_mode_failed = 1u;
    initialization_count_failure(initialization, method, status);
}

/**
 * @brief Writes @p value at @p bytes, little-endian.
 */
static void initialization_put_double_word(uint8_t *bytes, uint32_t value)
{
    for (uint32_t index = 0u; index < 4u; ++index)
        bytes[index] = (uint8_t) (value >> (8u * index));
}

/**
 * @brief The little-endian DWORD at @p bytes.
 */
static uint32_t initialization_double_word(const uint8_t *bytes)
{
    return (uint32_t) bytes[0] | ((uint32_t) bytes[1] << 8u) | ((uint32_t) bytes[2] << 16u) |
           ((uint32_t) bytes[3] << 24u);
}

/**
 * @brief Gives in @p out_value a Buffer of the @p length bytes at @p bytes.
 */
static InitializationStatus_t initialization_buffer(InitializationLoad_t *load, const uint8_t *bytes, uint32_t length,
                                                    InitializationValue_t *out_value)
{
    return advanced_configuration_and_power_interface_machine_language_value_allocate_copy(
        &load->heap, &load->space, INITIALIZATION_VALUE(BUFFER), length, bytes, length, out_value);
}

/**
 * @brief Evaluates an _OSC with @p uuid, revision 1 and the two DWORDs @p query and @p capabilities,
 *        and gives in @p out_returned the two it returns; a result other than a Buffer of at least 8
 *        bytes is TYPE_MISMATCH.
 */
static InitializationStatus_t initialization_operating_system_capabilities(InitializationLoad_t *load, uint32_t method,
                                                                           const uint8_t uuid[16], uint32_t query,
                                                                           uint32_t capabilities,
                                                                           uint32_t out_returned[2])
{
    uint8_t double_words[8];
    uint8_t scratch[8];
    const uint8_t *bytes = NULL;
    uint32_t length = 0u;
    InitializationValue_t result = {0};
    InitializationValue_t arguments[4] = {
        {0},
        {.kind = INITIALIZATION_VALUE(INTEGER), .payload = INITIALIZATION_REVISION},
        {.kind = INITIALIZATION_VALUE(INTEGER), .payload = 2u},
        {0},
    };

    initialization_put_double_word(double_words, query);
    initialization_put_double_word(double_words + 4u, capabilities);

    InitializationStatus_t status = initialization_buffer(load, uuid, 16u, &arguments[0]);

    if (status == INITIALIZATION_OK)
        status = initialization_buffer(load, double_words, sizeof(double_words), &arguments[3]);
    if (status == INITIALIZATION_OK)
        status = advanced_configuration_and_power_interface_machine_language_evaluate_node(load, method, arguments, 4u,
                                                                                           &result);
    if (status == INITIALIZATION_OK && (result.kind != INITIALIZATION_VALUE(BUFFER) ||
                                        advanced_configuration_and_power_interface_machine_language_value_bytes(
                                            &load->heap, &result, 64u, scratch, &bytes, &length) != INITIALIZATION_OK ||
                                        length < sizeof(double_words)))
        status = ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_STATUS_TYPE_MISMATCH;
    if (status == INITIALIZATION_OK)
    {
        out_returned[0] = initialization_double_word(bytes);
        out_returned[1] = initialization_double_word(bytes + 4u);
    }
    advanced_configuration_and_power_interface_machine_language_value_release(&load->heap, &load->space, &result);
    advanced_configuration_and_power_interface_machine_language_value_release(&load->heap, &load->space, &arguments[0]);
    advanced_configuration_and_power_interface_machine_language_value_release(&load->heap, &load->space, &arguments[3]);
    return status;
}

/**
 * @brief Asks \_SB._OSC for the DWORD 2 bits the kernel claims, none, with a query then a commit of what
 *        the query granted (§3.8 step 6), and records how it answered.
 */
static void initialization_negotiate_platform(InitializationLoad_t *load, Initialization_t *initialization)
{
    const uint32_t method =
        initialization_object(load, initialization_object(load, INITIALIZATION_ROOT, "_SB_"), "_OSC");
    uint32_t returned[2] = {0u, 0u};

    if (method == 0u)
        return;

    InitializationStatus_t status = initialization_operating_system_capabilities(
        load, method, initialization_platform_uuid, INITIALIZATION_QUERY, INITIALIZATION_PLATFORM_CLAIMS, returned);

    if (status == INITIALIZATION_OK && (returned[0] & INITIALIZATION_REFUSED) == 0u)
        status = initialization_operating_system_capabilities(load, method, initialization_platform_uuid, 0u,
                                                              returned[1] & INITIALIZATION_PLATFORM_CLAIMS, returned);
    if (status != INITIALIZATION_OK)
    {
        initialization->platform_capabilities = INITIALIZATION_PLATFORM(FAILED);
        initialization_count_failure(initialization, method, status);
        return;
    }
    initialization->platform_capabilities = ((returned[0] & INITIALIZATION_REFUSED) != 0u) ?
                                                INITIALIZATION_PLATFORM(REFUSED) :
                                                INITIALIZATION_PLATFORM(GRANTED);
}

/**
 * @brief Evaluates a _PDC with a buffer of revision 1 that holds the one DWORD @p capabilities.
 */
static InitializationStatus_t initialization_processor_driver_capabilities(InitializationLoad_t *load, uint32_t method,
                                                                           uint32_t capabilities)
{
    uint8_t double_words[12];
    InitializationValue_t buffer = {0};

    initialization_put_double_word(double_words, INITIALIZATION_REVISION);
    initialization_put_double_word(double_words + 4u, 1u);
    initialization_put_double_word(double_words + 8u, capabilities);

    InitializationStatus_t status = initialization_buffer(load, double_words, sizeof(double_words), &buffer);

    if (status == INITIALIZATION_OK)
        status = initialization_evaluate(load, method, &buffer, 1u);
    advanced_configuration_and_power_interface_machine_language_value_release(&load->heap, &load->space, &buffer);
    return status;
}

/**
 * @brief Gives a bound processor object @p capabilities through its _OSC with Intel's UUID, a commit
 *        without a query, or through its _PDC when it has no _OSC (§3.8 step 7), counted.
 */
static void initialization_negotiate_processor(InitializationLoad_t *load, Initialization_t *initialization,
                                               uint32_t processor, uint32_t capabilities)
{
    uint32_t method = initialization_object(load, processor, "_OSC");
    uint32_t returned[2] = {0u, 0u};
    InitializationStatus_t status = INITIALIZATION_OK;

    ++initialization->processor_capabilities;
    if (method != 0u)
    {
        status = initialization_operating_system_capabilities(load, method, initialization_processor_uuid, 0u,
                                                              capabilities, returned);
        if (status == INITIALIZATION_OK && (returned[0] & INITIALIZATION_REFUSED) != 0u)
            ++initialization->processor_capabilities_refused;
    }
    else
    {
        method = initialization_object(load, processor, "_PDC");
        ++initialization->processor_capabilities_legacy;
        status = initialization_processor_driver_capabilities(load, method, capabilities);
    }
    if (status == INITIALIZATION_OK)
        return;
    ++initialization->processor_capabilities_failed;
    initialization_count_failure(initialization, method, status);
}

/**
 * @brief Gives @p index, when it is a processor object with an _OSC or a _PDC that binds to a CPU slot, the
 *        capabilities of its C-states, and MWAIT's when the processors implement it (§3.8 step 7); counts it when
 *        it binds to none.
 */
static void initialization_negotiate_slot(InitializationLoad_t *load, Initialization_t *initialization,
                                          const InitializationMachine_t *machine, uint32_t index)
{
    const uint8_t type = initialization_node(load, index)->type;

    if ((type != INITIALIZATION_NODE(PROCESSOR) && type != INITIALIZATION_NODE(DEVICE)) ||
        !initialization_holds_capabilities(load, index) ||
        !advanced_configuration_and_power_interface_processor_object(load, initialization, index))
        return;
    if (advanced_configuration_and_power_interface_processor_slot(load, machine, initialization, index) ==
        ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_PROCESSOR_IDLE_NO_SLOT)
    {
        ++initialization->processors_unbound;
        return;
    }
    initialization_negotiate_processor(load, initialization, index,
                                       INITIALIZATION_C_STATES |
                                           (machine->monitor_wait ? INITIALIZATION_MONITOR_WAIT : 0u));
}

/**
 * @brief Step 7 for @p index, as initialization_negotiate_slot gives it, then the late initialisation of the
 *        tables its evaluations loaded, its _HID's and _UID's included (§3.8).
 *
 * @return Whether those tables declared a device or processor that holds an _OSC or a _PDC, or gave one an _OSC or
 *         a _PDC.
 */
static bool initialization_negotiate_bound(InitializationLoad_t *load, Initialization_t *initialization,
                                           const InitializationMachine_t *machine, uint32_t index)
{
    initialization_negotiate_slot(load, initialization, machine, index);
    return initialization_settle(load, initialization, 0u);
}

/**
 * @brief The table that gave @p scope its child @p name, counted from 1, an Alias's own table for an Alias; 0 when
 *        that child holds no object.
 */
static uint16_t initialization_object_owner(InitializationLoad_t *load, uint32_t scope, const char *name)
{
    if (initialization_object(load, scope, name) == 0u)
        return 0u;
    return initialization_node(load, advanced_configuration_and_power_interface_machine_language_namespace_find_child(
                                         &load->space, scope, initialization_name(name)))
        ->owner;
}

/**
 * @brief Whether the tables past the first @p first, up to the first @p last, declared the processor object
 *        @p index, or gave it the first of the _OSC and _PDC it holds: step 7 had nothing to give its capabilities to,
 *        or no method to give them through, before those tables.
 */
static bool initialization_capable_late(InitializationLoad_t *load, uint32_t index, uint32_t first, uint32_t last)
{
    const uint16_t operating_system_capabilities_owner = initialization_object_owner(load, index, "_OSC");
    const uint16_t processor_driver_capabilities_owner = initialization_object_owner(load, index, "_PDC");
    const uint16_t earliest = (operating_system_capabilities_owner == 0u ||
                               (processor_driver_capabilities_owner != 0u &&
                                processor_driver_capabilities_owner < operating_system_capabilities_owner)) ?
                                  processor_driver_capabilities_owner :
                                  operating_system_capabilities_owner;

    return initialization_is_late(load, index, first, last) || (earliest > first && earliest <= last);
}

/**
 * @brief Gives step 7's capabilities, in declaration order, to the processor objects that step 7's walk, at
 *        @p walking, no longer reaches, those above @p walking included, and that the tables past the first @p first,
 *        up to the first @p last, declare or give their first _OSC or _PDC; their late initialisation marked them, so
 *        this walks only the subtrees the marks lead to, as step 7 does.
 *
 * @return Whether the tables these evaluations loaded declared a device or processor that holds an _OSC or a _PDC,
 *         or gave one an _OSC or a _PDC.
 */
static bool initialization_negotiate_late(InitializationLoad_t *load, Initialization_t *initialization,
                                          const InitializationMachine_t *machine, uint32_t first, uint32_t last,
                                          uint32_t walking)
{
    bool capabilities = false;

    for (uint32_t index = initialization_next(load, INITIALIZATION_ROOT, true); index != 0u;
         index = initialization_next(load, index, initialization_capable(load, index)))
        if (initialization_capable(load, index) && initialization_capable_late(load, index, first, last) &&
            !initialization_reached_later(load, index, walking))
            capabilities |= initialization_negotiate_bound(load, initialization, machine, index);
    return capabilities;
}

/**
 * @brief Gives step 7's capabilities to the processor objects that the tables past the first @p first declare, or
 *        give their first _OSC or _PDC, behind step 7's walk, at @p walking, until those tables load no other table
 *        (§3.8); the walk gives the others theirs. A round looks for them only when the tables before it declared a
 *        device or processor that holds an _OSC or a _PDC, or gave one an _OSC or a _PDC, as @p capabilities tells of
 *        the first: Intel's tables, which a _PDC loads, add other methods to processors declared already.
 */
static void initialization_negotiate_behind(InitializationLoad_t *load, Initialization_t *initialization,
                                            const InitializationMachine_t *machine, uint32_t first, bool capabilities,
                                            uint32_t walking)
{
    while (capabilities)
    {
        const uint32_t last = load->table_count;

        capabilities = initialization_negotiate_late(load, initialization, machine, first, last, walking);
        first = last;
    }
}

/**
 * @brief Gives every processor object with an _OSC or a _PDC that binds to a CPU slot its capabilities, in
 *        declaration order (§3.8 step 7), walking only the subtrees the pre-pass marked; the processors that the
 *        tables an evaluation loads declare, or give their first _OSC or _PDC, behind the walk get theirs once it
 *        returns.
 */
static void initialization_negotiate_processors(InitializationLoad_t *load, Initialization_t *initialization,
                                                const InitializationMachine_t *machine)
{
    if (!initialization_capable(load, INITIALIZATION_ROOT))
        return;
    for (uint32_t index = initialization_next(load, INITIALIZATION_ROOT, true); index != 0u;
         index = initialization_next(load, index, initialization_capable(load, index)))
    {
        if (!initialization_capable(load, index))
            continue;

        const uint32_t tables = load->table_count;
        const bool capabilities = initialization_negotiate_bound(load, initialization, machine, index);

        initialization_negotiate_behind(load, initialization, machine, tables, capabilities, index);
    }
}

void advanced_configuration_and_power_interface_initialize_namespace(InitializationLoad_t *load,
                                                                     const InitializationMachine_t *machine,
                                                                     Initialization_t *out_initialization,
                                                                     InitializationIdle_t *out_idle)
{
    const uint32_t declared = load->table_count;
    bool regions = false;
    bool devices = false;
    bool capabilities = false;

    memset(out_initialization, 0, sizeof(*out_initialization));
    initialization_find_initializations(load, out_initialization);
    initialization_run_ini(load, out_initialization, INITIALIZATION_ROOT);
    initialization_run_ini(load, out_initialization, initialization_object(load, INITIALIZATION_ROOT, "_SB_"));
    if (load->table_count != declared)
        initialization_mark_late(load, out_initialization, declared, load->table_count, &regions, &devices,
                                 &capabilities);
    out_initialization->tables = load->table_count;

    const uint32_t covered = out_initialization->tables;

    initialization_register(load, out_initialization, covered);
    initialization_settle(load, out_initialization, INITIALIZATION_ROOT);
    initialization_walk(load, out_initialization);
    initialization_tell_interrupt_model(load, out_initialization, machine);
    initialization_negotiate_platform(load, out_initialization);
    initialization_settle(load, out_initialization, 0u);
    initialization_negotiate_processors(load, out_initialization, machine);
    advanced_configuration_and_power_interface_processor_idle_publish(load, machine, out_initialization, out_idle);
}

bool advanced_configuration_and_power_interface_initialization_read_status(InitializationLoad_t *load,
                                                                           Initialization_t *initialization,
                                                                           uint32_t device, uint64_t *out_status)
{
    return initialization_read_status(load, initialization, device, out_status) == INITIALIZATION_OK;
}

InitializationStatus_t advanced_configuration_and_power_interface_initialization_evaluate_status(
    InitializationLoad_t *load, Initialization_t *initialization, uint32_t device, uint64_t *out_status)
{
    return initialization_read_status(load, initialization, device, out_status);
}

bool advanced_configuration_and_power_interface_initialization_read_integer(InitializationLoad_t *load,
                                                                            Initialization_t *initialization,
                                                                            uint32_t object, uint64_t *out_value)
{
    InitializationValue_t result;
    bool forbidden = false;
    InitializationStatus_t status =
        advanced_configuration_and_power_interface_machine_language_evaluate_node(load, object, NULL, 0u, &result);

    if (status == INITIALIZATION_OK)
        status = advanced_configuration_and_power_interface_machine_language_value_to_integer(
            &load->heap, &result, (load->integer_bits == 32u) ? 32u : 64u, out_value, &forbidden);
    load->evaluation.forbidden_conversions += forbidden ? 1u : 0u;
    advanced_configuration_and_power_interface_machine_language_value_release(&load->heap, &load->space, &result);
    if (status == INITIALIZATION_OK)
        return true;
    initialization_count_failure(initialization, object, status);
    return false;
}

void advanced_configuration_and_power_interface_initialization_negotiate(InitializationLoad_t *load,
                                                                         const InitializationMachine_t *machine,
                                                                         Initialization_t *initialization,
                                                                         uint32_t processor)
{
    initialization_negotiate_bound(load, initialization, machine, processor);
}

void advanced_configuration_and_power_interface_initialization_settle(InitializationLoad_t *load,
                                                                      Initialization_t *initialization)
{
    if (load->table_count != initialization->tables)
        initialization_settle(load, initialization, 0u);
}

void advanced_configuration_and_power_interface_initialization_count_failure(Initialization_t *initialization,
                                                                             uint32_t node,
                                                                             InitializationStatus_t status)
{
    initialization_count_failure(initialization, node, status);
}

const char *advanced_configuration_and_power_interface_platform_capabilities_name(uint32_t capabilities)
{
    static const char *const names[] = {"absent", "granted", "refused", "failed"};

    return (capabilities < sizeof(names) / sizeof(names[0])) ? names[capabilities] : "unknown";
}

void advanced_configuration_and_power_interface_machine_language_initialize(bool monitor_wait, uint8_t interrupt_model)
{
    const InitializationMachine_t machine = {
        .madt = advanced_configuration_and_power_interface_madt_is_available() ?
                    advanced_configuration_and_power_interface_madt() :
                    NULL,
        .monitor_wait = monitor_wait,
        .fadt = &advanced_configuration_and_power_interface_directory()->fixed_description,
        .mode = advanced_configuration_and_power_interface_mode()->outcome,
        .interrupt_model = interrupt_model,
    };

    const AdvancedConfigurationAndPowerInterfaceHost_t *host = &advanced_configuration_and_power_interface_machine_host;
    const AdvancedConfigurationAndPowerInterfaceTarget_t target = host->target(host->context);
    const bool opened = advanced_configuration_and_power_interface_machine_language_open(
        &initialization_boot_load, host, target.max_nodes, target.max_arena_bytes);

    initialization_boot_load.skips_bodies = INITIALIZATION_SKIPS_BODIES;
    if (opened)
    {
        advanced_configuration_and_power_interface_machine_language_load_directory(
            &initialization_boot_load, advanced_configuration_and_power_interface_directory());
        advanced_configuration_and_power_interface_initialize_namespace(
            &initialization_boot_load, &machine, &initialization_boot, &initialization_boot_idle);
        advanced_configuration_and_power_interface_interrupt_routing_publish(
            &initialization_boot_load, &machine, &initialization_boot, &initialization_boot_routing);
    }
}

const InitializationLoad_t *advanced_configuration_and_power_interface_machine_language(void)
{
    return &initialization_boot_load;
}

const Initialization_t *advanced_configuration_and_power_interface_initialization(void) { return &initialization_boot; }

const InitializationIdle_t *advanced_configuration_and_power_interface_processor_idle(void)
{
    return &initialization_boot_idle;
}

const InitializationRouting_t *advanced_configuration_and_power_interface_interrupt_routing(void)
{
    return &initialization_boot_routing;
}

AdvancedConfigurationAndPowerInterfaceSoftOffOutcome_t advanced_configuration_and_power_interface_turn_machine_off(void)
{
    return advanced_configuration_and_power_interface_soft_off(
        &initialization_boot_load, &advanced_configuration_and_power_interface_directory()->fixed_description);
}
