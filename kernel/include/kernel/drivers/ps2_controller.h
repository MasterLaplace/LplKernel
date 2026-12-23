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
 * @file ps2_controller.h
 * @brief The PS/2 controller: the keyboard and the mouse behind one data port.
 *
 * @author @MasterLaplace
 * @version 0.0.0
 * @date 2026-12-23
 **************************************************************************/

#ifndef KERNEL_DRIVERS_PS2_CONTROLLER_H
#define KERNEL_DRIVERS_PS2_CONTROLLER_H

#include <stdint.h>

#define PERSONAL_SYSTEM_2_DATA_PORT    0x60u
#define PERSONAL_SYSTEM_2_STATUS_PORT  0x64u
#define PERSONAL_SYSTEM_2_COMMAND_PORT 0x64u

#define PERSONAL_SYSTEM_2_STATUS_OUTPUT_FULL 0x01u /**< The data port holds a byte to read. */
#define PERSONAL_SYSTEM_2_STATUS_INPUT_FULL  0x02u /**< The controller has not taken the last byte written yet. */
#define PERSONAL_SYSTEM_2_STATUS_FROM_AUX    0x20u /**< The byte to read comes from the mouse. */

/**
 * @brief Reads the byte the controller holds, if any, and gives it to the device it comes from.
 *
 * @details Called by the handlers of both lines: a controller may raise the keyboard's line for a mouse byte, or a
 *          line whose byte the other handler has already read. Both run on the boot processor with interrupts
 *          disabled, so each ring still has one producer.
 */
extern void personal_system_2_controller_receive_byte(void);

#endif /* KERNEL_DRIVERS_PS2_CONTROLLER_H */
