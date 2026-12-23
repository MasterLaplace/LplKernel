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
 * @file initialization.h
 * @brief The initialisation sequence of the ACPI namespace: \_INI and \_SB._INI, the _REG of PCI_Config
 *        regions, the _STA and _INI walk, the firmware handshake, the C-states of each CPU, and the boot's
 *        load that runs them.
 *
 * Layer L6 of the specification (docs/acpi/specification.md, §3.8): ordinary kernel code that asks
 * the interpreter to evaluate objects and reads plain results. A failure is counted and the sequence
 * goes on.
 *
 * @author @MasterLaplace
 * @version 0.0.0
 * @date 2026-10-26
 **************************************************************************/

#ifndef KERNEL_ACPI_INITIALIZATION_H
#define KERNEL_ACPI_INITIALIZATION_H

#include <kernel/acpi/machine_language.h>
#include <kernel/acpi/soft_off.h>
#include <kernel/acpi/tables.h>

#include <stdbool.h>
#include <stdint.h>

struct AdvancedConfigurationAndPowerInterfaceProcessorIdleTable;

/**
 * @brief How the platform-wide \_SB._OSC answered (§3.8 step 6).
 */
typedef enum AdvancedConfigurationAndPowerInterfacePlatformCapabilities {
    ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_PLATFORM_CAPABILITIES_ABSENT = 0,  /**< \_SB has no _OSC. */
    ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_PLATFORM_CAPABILITIES_GRANTED = 1, /**< The query and the commit
                                                                                       returned no error bit. */
    ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_PLATFORM_CAPABILITIES_REFUSED = 2, /**< One of them returned an error
                                                                                       bit in its DWORD 1. */
    ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_PLATFORM_CAPABILITIES_FAILED = 3,  /**< One of them failed, or returned
                                                                                       no Buffer of two DWORDs. */
} AdvancedConfigurationAndPowerInterfacePlatformCapabilities_t;

/**
 * @brief The interrupt model step 5 tells firmware through \_PIC (ACPI 6.6 §5.8.1).
 */
typedef enum AdvancedConfigurationAndPowerInterfaceInterruptModel {
    ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_INTERRUPT_MODEL_PIC = 0,  /**< PCI interrupts go through the 8259:
                                                                              \_PIC is not called, as firmware
                                                                              assumes this model until told. */
    ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_INTERRUPT_MODEL_APIC = 1, /**< They go through an I/O APIC: \_PIC (1). */
    ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_INTERRUPT_MODEL_UNKNOWN =
        0xFF, /**< \_PIC (1) failed: firmware may route in either model, so no route is taken (§3.11). */
} AdvancedConfigurationAndPowerInterfaceInterruptModel_t;

/**
 * @brief What the initialisation needs to know of the machine whose namespace it initialises.
 */
typedef struct AdvancedConfigurationAndPowerInterfaceInitializationMachine {
    const AdvancedConfigurationAndPowerInterfaceMadtState_t *madt; /**< The CPU slots processor objects bind to, or
                                                                        NULL: none binds. */
    bool monitor_wait; /**< The processors implement MONITOR/MWAIT, so _CST may name MWAIT hints. */
    const AdvancedConfigurationAndPowerInterfaceFixedDescription_t *fadt; /**< SMI_CMD and CST_CNT, which step 8
                                                                               writes, or NULL: nothing written. */
    uint8_t mode;            /**< How step 0 ended: an ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MODE_* outcome. */
    uint8_t interrupt_model; /**< Where the kernel sends PCI interrupts: an
                                  ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_INTERRUPT_MODEL_* value, which step 5
                                  tells firmware. */
} AdvancedConfigurationAndPowerInterfaceInitializationMachine_t;

/**
 * @brief What the initialisation of a namespace ran and counted (§3.8 steps 2 to 9).
 */
typedef struct AdvancedConfigurationAndPowerInterfaceInitialization {
    uint32_t initializations;               /**< _INI methods run, \_INI and \_SB._INI included. */
    uint32_t initialization_failed;         /**< Of those, the ones that failed. */
    uint32_t registrations;                 /**< _REG (PCI_Config, 1) run, one per scope that declares such a region. */
    uint32_t region_registration_failed;    /**< Of those, the ones that failed. */
    uint32_t devices;                       /**< Devices, processors and thermal zones in the namespace. */
    uint32_t status_evaluations;            /**< _STA objects evaluated: by step 4 and the late initialisations
                                                 only in subtrees that hold an _INI, and by step 8 on each
                                                 processor object with a _CST and on the devices above it, once
                                                 by its walk and once per round of the pass after it. */
    uint32_t status_failed;                 /**< Of those, the ones whose evaluation failed or gave no Integer, String
                                                 or Buffer. */
    uint32_t status_invalid;                /**< Of those, the results ACPI 6.6 calls invalid, walked as any other. */
    uint32_t pic_mode_deferred;             /**< 1 when \_PIC exists and was not called: PCI interrupts go through the
                                                 8259. */
    uint32_t pic_mode_told;                 /**< 1 when \_PIC (1) ran and returned: they go through an I/O APIC. */
    uint32_t pic_mode_failed;               /**< 1 when \_PIC (1) failed, counted under its status. */
    uint32_t platform_capabilities;         /**< An ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_PLATFORM_CAPABILITIES_*
                                                 value. */
    uint32_t processor_capabilities;        /**< Processors bound to a CPU slot that were handed the capabilities,
                                                 through _OSC, or _PDC without one, whatever the answer. */
    uint32_t processor_capabilities_legacy; /**< Of those, the ones given them through _PDC. */
    uint32_t processor_capabilities_refused; /**< Of those, the ones whose _OSC returned an error bit. */
    uint32_t processor_capabilities_failed;  /**< Of those, the ones whose _OSC or _PDC failed, or whose _OSC
                                                  returned no Buffer of two DWORDs. */
    uint32_t processors_unbound;             /**< Processor objects with an _OSC or a _PDC that bind to no CPU
                                                  slot, and were given nothing. */
    uint32_t tables;                         /**< Tables the sequence initialised: those loaded before its step 3,
                                                  then those Load and LoadTable added later, once their late
                                                  initialisation ran. */
    uint32_t late_initializations;           /**< Late initialisations of tables loaded at run time that evaluated
                                                  a _REG, a _STA or an _INI (§3.8). */
    uint32_t idle_control;                   /**< An ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_IDLE_CONTROL_* value. */
    uint32_t processor_idle;         /**< _CST evaluations of processor objects bound to a CPU slot, steps 8 and 9. */
    uint32_t processor_idle_failed;  /**< Of those, the ones that failed or gave a malformed package. */
    uint32_t processor_idle_absent;  /**< Processor objects with a _CST that _STA keeps out: not present nor
                                          functioning, not enabled, or below a device neither present nor
                                          functioning; they publish nothing. */
    uint32_t processor_idle_unbound; /**< Processor objects with a _CST that bind to no CPU slot, or to one an
                                          earlier object took, and publish nothing. */
    uint32_t idle_states_dropped;    /**< States past the ones a CPU slot publishes, counted and left out. */
    uint32_t processor_idle_changes; /**< Notifies 0x81 that evaluated a _CST once more, step 9. */
    uint32_t statuses[ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_MACHINE_LANGUAGE_STATUS_COUNT]; /**< The failures,
                                                                                                     per status. */
    uint32_t first_failure_node; /**< The object whose evaluation failed first, or 0. */
    uint8_t first_failure;       /**< Its status. */
} AdvancedConfigurationAndPowerInterfaceInitialization_t;

/**
 * @brief Initialises a loaded namespace as firmware expects (§3.8 steps 2 to 9): runs \_INI then
 *        \_SB._INI; runs _REG (PCI_Config, 1) once in every scope that declares a PCI_Config region,
 *        after which a region a method creates gets its _REG at once; walks the devices, processors and
 *        thermal zones in declaration order, evaluating _STA only in subtrees that hold an _INI; calls
 *        \_PIC (1) in the APIC model and leaves it uncalled in the PIC model; asks \_SB._OSC for nothing, a
 *        query then a commit; gives every processor object bound to a CPU slot the capabilities of its C-states
 *        through its _OSC, or its _PDC, one that a table loaded meanwhile declares, or gives its first _OSC or
 *        _PDC, behind that walk as soon as the evaluation that loaded it returns; publishes the C-states of each
 *        CPU slot from its processor object's _CST, a processor object a table loaded meanwhile declares given
 *        those capabilities first, after the others; then takes the Notifies the load and the sequence raised, a
 *        _CST changed since its evaluation evaluated once more, the tables these evaluations load published as
 *        the others, then their Notifies taken. A table Load or LoadTable adds once step 2 is over gets its late
 *        initialisation as soon as the evaluation that loaded it returns, or once step 3 is over for a table a
 *        _REG loaded: the _REG of step 3 in its scopes, then the _STA and _INI walk of step 4 over the device
 *        subtrees step 4 has gone past, once the devices above them whose _STA step 4 did not read are found
 *        present or functioning, and never under an absent one; step 4 initialises the devices it has not
 *        reached yet, so that no _INI runs twice.
 *
 * @param load               A load whose tables are decoded, its stacks free.
 * @param machine            The CPU slots, the processor features, the FADT, how step 0 ended and the interrupt
 *                           model.
 * @param out_initialization Receives what the sequence ran and counted; zeroed first.
 * @param out_idle           Receives the C-states of every CPU slot of the MADT, those slots zeroed first.
 */
extern void advanced_configuration_and_power_interface_initialize_namespace(
    AdvancedConfigurationAndPowerInterfaceMachineLanguageLoad_t *load,
    const AdvancedConfigurationAndPowerInterfaceInitializationMachine_t *machine,
    AdvancedConfigurationAndPowerInterfaceInitialization_t *out_initialization,
    struct AdvancedConfigurationAndPowerInterfaceProcessorIdleTable *out_idle);

/**
 * @brief Reads the _STA of a device, processor or thermal zone as step 4 reads it, counted with step 4's:
 *        0x0F without one, a String or a Buffer converted as an operand is (§5.2), and a result ACPI 6.6
 *        §6.3.7 calls invalid counted and kept as it is.
 *
 * @param load           The load.
 * @param initialization The counts the sequence keeps, the _STA evaluations among them.
 * @param device         The node whose _STA is read.
 * @param out_status     Receives the status.
 * @return false when its evaluation failed or gave no Integer, String or Buffer, counted.
 */
extern bool advanced_configuration_and_power_interface_initialization_read_status(
    AdvancedConfigurationAndPowerInterfaceMachineLanguageLoad_t *load,
    AdvancedConfigurationAndPowerInterfaceInitialization_t *initialization, uint32_t device, uint64_t *out_status);

/**
 * @brief Reads the _STA of a device as advanced_configuration_and_power_interface_initialization_read_status reads
 *        it, and says why a read failed, as Linux v6.17 tells a _STA whose evaluation does not find a name from
 *        one that fails otherwise (find_child_checks).
 *
 * @param load           The load.
 * @param initialization The counts the sequence keeps, the _STA evaluations among them.
 * @param device         The node whose _STA is read.
 * @param out_status     Receives the status, 0x0F without a _STA.
 * @return OK when it was read or there is none; otherwise the status its evaluation or conversion failed with,
 *         counted, NAME_NOT_FOUND among them when it names an object that does not exist.
 */
extern AdvancedConfigurationAndPowerInterfaceMachineLanguageStatus_t
advanced_configuration_and_power_interface_initialization_evaluate_status(
    AdvancedConfigurationAndPowerInterfaceMachineLanguageLoad_t *load,
    AdvancedConfigurationAndPowerInterfaceInitialization_t *initialization, uint32_t device, uint64_t *out_status);

/**
 * @brief Evaluates @p object, data or a method, and converts what it gives into an Integer as an operand is
 *        converted (§5.2); a failure is counted under its status.
 *
 * @param load           The load.
 * @param initialization The counts the sequence keeps.
 * @param object         The node.
 * @param out_value      Receives the Integer.
 * @return false when the evaluation failed or gave nothing an Integer converts from, counted.
 */
extern bool advanced_configuration_and_power_interface_initialization_read_integer(
    AdvancedConfigurationAndPowerInterfaceMachineLanguageLoad_t *load,
    AdvancedConfigurationAndPowerInterfaceInitialization_t *initialization, uint32_t object, uint64_t *out_value);

/**
 * @brief Gives @p processor what step 7 gives a processor object (§3.8 step 7): when it has an _OSC or a
 *        _PDC and binds to a CPU slot, the capabilities of its C-states through them, then the late
 *        initialisation of the tables that loaded; counted as step 7 counts.
 *
 * @param load           The load, step 4 over.
 * @param machine        The CPU slots and the processor features.
 * @param initialization The counts the sequence keeps.
 * @param processor      The node, any type: nothing is given to one that is no processor object.
 */
extern void advanced_configuration_and_power_interface_initialization_negotiate(
    AdvancedConfigurationAndPowerInterfaceMachineLanguageLoad_t *load,
    const AdvancedConfigurationAndPowerInterfaceInitializationMachine_t *machine,
    AdvancedConfigurationAndPowerInterfaceInitialization_t *initialization, uint32_t processor);

/**
 * @brief Runs the late initialisation of the tables Load and LoadTable added since the last one (§3.8),
 *        once step 4 is over: what an evaluation of _CST in step 8 or step 9 loaded. Nothing runs when no
 *        table was added.
 *
 * @param load           The load.
 * @param initialization The counts the sequence keeps, its count of tables initialised among them.
 */
extern void advanced_configuration_and_power_interface_initialization_settle(
    AdvancedConfigurationAndPowerInterfaceMachineLanguageLoad_t *load,
    AdvancedConfigurationAndPowerInterfaceInitialization_t *initialization);

/**
 * @brief Counts a failed evaluation under its status, the first one kept as the one the acpi.init record
 *        names.
 *
 * @param initialization The counts.
 * @param node           The object whose evaluation failed.
 * @param status         Why, not OK.
 */
extern void advanced_configuration_and_power_interface_initialization_count_failure(
    AdvancedConfigurationAndPowerInterfaceInitialization_t *initialization, uint32_t node,
    AdvancedConfigurationAndPowerInterfaceMachineLanguageStatus_t status);

/**
 * @brief The name the telemetry gives a platform _OSC answer.
 *
 * @param capabilities An ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_PLATFORM_CAPABILITIES_* value.
 * @return "absent", "granted", "refused" or "failed"; "unknown" for any other value.
 */
extern const char *advanced_configuration_and_power_interface_platform_capabilities_name(uint32_t capabilities);

/**
 * @brief Loads this machine's definition blocks at boot, into the boot's load, with the caps of the
 *        build's profile, and initialises the namespace they build (§3.8 steps 1 to 9), its processor
 *        objects bound to the boot's MADT, after the boot's switch to ACPI mode; then publishes the routes of
 *        the PCI interrupt pins of its root buses and of the buses below the bridges it describes (§3.11).
 *
 * @param monitor_wait    The processors implement MONITOR/MWAIT.
 * @param interrupt_model Where the kernel sends PCI interrupts: an
 *                        ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_INTERRUPT_MODEL_* value.
 */
extern void advanced_configuration_and_power_interface_machine_language_initialize(bool monitor_wait,
                                                                                   uint8_t interrupt_model);

/**
 * @brief The boot's load, which advanced_configuration_and_power_interface_machine_language_initialize fills.
 *
 * @return The load, never NULL.
 */
extern const AdvancedConfigurationAndPowerInterfaceMachineLanguageLoad_t *
advanced_configuration_and_power_interface_machine_language(void);

/**
 * @brief What the boot's initialisation ran and counted.
 *
 * @return The counts, never NULL: zero until advanced_configuration_and_power_interface_machine_language_initialize
 *         runs, and when the boot's namespace could not be opened.
 */
extern const AdvancedConfigurationAndPowerInterfaceInitialization_t *
advanced_configuration_and_power_interface_initialization(void);

/**
 * @brief The C-states the boot's initialisation published for each CPU slot (§3.10).
 *
 * @return The table, never NULL: no slot until advanced_configuration_and_power_interface_machine_language_initialize
 *         runs, and when the boot's namespace could not be opened.
 */
extern const struct AdvancedConfigurationAndPowerInterfaceProcessorIdleTable *
advanced_configuration_and_power_interface_processor_idle(void);

/**
 * @brief Turns this machine off (advanced_configuration_and_power_interface_soft_off), with the boot's load and the
 *        FADT of the boot's directory; needs the kernel tick running.
 *
 * @return Why the machine still runs.
 */
extern AdvancedConfigurationAndPowerInterfaceSoftOffOutcome_t
advanced_configuration_and_power_interface_turn_machine_off(void);

#endif /* KERNEL_ACPI_INITIALIZATION_H */
