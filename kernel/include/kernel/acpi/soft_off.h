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
 * @file soft_off.h
 * @brief Turning the machine off: from the working state to the soft off state, S5 (ACPI 6.6 §16.1.7).
 *
 * Layer L6 of the specification (docs/acpi/specification.md, §3.12): ordinary kernel code that asks the
 * interpreter to evaluate objects and reads plain results.
 *
 * @author @MasterLaplace
 * @version 0.0.0
 * @date 2026-12-23
 **************************************************************************/

#ifndef KERNEL_ACPI_SOFT_OFF_H
#define KERNEL_ACPI_SOFT_OFF_H

#include <kernel/acpi/machine_language.h>
#include <kernel/acpi/tables.h>

#include <stdint.h>

/**
 * @brief Why the machine still runs after advanced_configuration_and_power_interface_soft_off.
 */
typedef enum AdvancedConfigurationAndPowerInterfaceSoftOffOutcome {
    ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SOFT_OFF_UNREACHABLE = 0,   /**< No FADT, no namespace, or a register
                                                                                it needs is absent or out of this
                                                                                layer's reach; nothing was run nor
                                                                                written. */
    ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SOFT_OFF_NO_TYPE = 1,       /**< `\_S5` is absent, fails, or gives no
                                                                                type; nothing was written. */
    ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SOFT_OFF_STILL_RUNNING = 2, /**< The registers were written twice, and
                                                                                the machine still runs. */
} AdvancedConfigurationAndPowerInterfaceSoftOffOutcome_t;

/**
 * @brief Turns the platform off: returns only when it still runs.
 *
 * @details Runs `\_TTS (5)` then `\_PTS (5)`, each when the platform has it, a failure being logged and not stopping
 *          the rest. Then, on fixed hardware, disables every GPE and clears the event status bits, so that an event
 *          already there does not turn the machine on again, writes the types `\_S5` gives to PM1a_CNT and
 *          PM1b_CNT, and writes them again with SLP_EN; on a hardware-reduced platform, clears WAK_STS and writes
 *          the type with SLP_EN to SLEEP_CONTROL_REG. SLP_EN is written twice, ten seconds being waited after each.
 *
 * @param load The load that holds the platform's namespace, its stacks free.
 * @param fadt The platform's normalised FADT.
 * @return Why the machine still runs.
 */
extern AdvancedConfigurationAndPowerInterfaceSoftOffOutcome_t advanced_configuration_and_power_interface_soft_off(
    AdvancedConfigurationAndPowerInterfaceMachineLanguageLoad_t *load,
    const AdvancedConfigurationAndPowerInterfaceFixedDescription_t *fadt);

/**
 * @brief The name COM1 gives an outcome.
 *
 * @param outcome An ADVANCED_CONFIGURATION_AND_POWER_INTERFACE_SOFT_OFF_* outcome.
 * @return Its name, such as "still-running", or "unknown" for a value that names none.
 */
extern const char *advanced_configuration_and_power_interface_soft_off_outcome_name(uint8_t outcome);

#endif /* KERNEL_ACPI_SOFT_OFF_H */
