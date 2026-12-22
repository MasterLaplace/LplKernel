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
 * @file page_attribute_table.h
 * @brief The page attribute table, with one entry turned to write-combining.
 *
 * A write-combining page gathers stores into line-sized bursts, where a write-through or uncacheable one sends each
 * store on its own, which is what a framebuffer pays for. Intel SDM vol. 3, "Page Attribute Table (PAT)": entry 4
 * of IA32_PAT becomes write-combining. A page selects it with its PAT bit set and PWT and PCD clear, so the four
 * entries reached without that bit, and every mapping that uses them, keep their reset types. Every processor has
 * to hold the same table, so each one programs its own.
 *
 * @author @MasterLaplace
 * @version 0.0.0
 * @date 2026-12-22
 **************************************************************************/

#ifndef KERNEL_CPU_PAGE_ATTRIBUTE_TABLE_H
#define KERNEL_CPU_PAGE_ATTRIBUTE_TABLE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PAGE_ATTRIBUTE_TABLE_REGISTER 0x277u /**< IA32_PAT. */

/**
 * @brief Turns entry 4 of this processor's table into write-combining, and does nothing on a processor without one.
 */
extern void page_attribute_table_initialize_on_this_processor(void);

/**
 * @brief Whether a page may set its PAT bit to combine writes. Without the table the bit is reserved, and setting it
 *        faults.
 *
 * @return true when this processor has a page attribute table.
 */
extern bool page_attribute_table_is_available(void);

#ifdef __cplusplus
}
#endif

#endif /* !KERNEL_CPU_PAGE_ATTRIBUTE_TABLE_H */
