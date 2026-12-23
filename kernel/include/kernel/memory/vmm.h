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
 * @file vmm.h
 * @brief Virtual Memory Manager for the kernel address space.
 *
 * @author @MasterLaplace
 * @version 0.0.0
 * @date 2026-03-17
 **************************************************************************/

#ifndef KERNEL_MEMORY_VMM_H_
#define KERNEL_MEMORY_VMM_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @name VMM Regions
 * @{
 */
#define KERNEL_VMM_DYNAMIC_START 0xD0000000u
#define KERNEL_VMM_DYNAMIC_END   0xF0000000u
#define KERNEL_VMM_DYNAMIC_SIZE  (KERNEL_VMM_DYNAMIC_END - KERNEL_VMM_DYNAMIC_START)
/** @} */

#define KERNEL_VMM_NO_FREE_RUN 0xFFFFFFFFu /**< What kernel_vmm_first_free_run gives when no run is free. */

/**
 * @brief The first run of @p run_pages free pages a page bitmap holds, as kernel_vmm_reserve_pages searches its own.
 *
 * @details First fit, from page 0: a page whose bit is set is taken. A byte whose eight pages are all taken is
 *          stepped over whole, so that a search crosses a long reservation, such as the namespace's node array, in
 *          one step per eight pages; the run found is the one a search page by page finds.
 *
 * @param bitmap     One bit per page, page i at bit i % 8 of byte i / 8, set when the page is taken.
 * @param page_count Pages the bitmap covers.
 * @param run_pages  Pages the run needs.
 * @return The index of the run's first page, or KERNEL_VMM_NO_FREE_RUN when none is free or @p run_pages is 0 or
 *         more than @p page_count.
 */
uint32_t kernel_vmm_first_free_run(const uint8_t *bitmap, uint32_t page_count, uint32_t run_pages);

/**
 * @brief Initialize the Virtual Memory Manager.
 *
 * @details It reads the memory type range registers first (memory_type_range_registers_initialize), before any
 *          window is mapped, since they decide the memory type of a window on reserved memory.
 *
 * @return true.
 */
bool kernel_vmm_initialize(void);

/**
 * @brief Allocate a contiguous range of virtual pages and map them to physical frames.
 *
 * @param page_count Number of pages to allocate.
 * @return Virtual address of the allocated range, or NULL on failure.
 */
void *kernel_vmm_alloc_pages(uint32_t page_count);

/**
 * @brief Reserve a range of virtual pages without mapping them.
 *
 * @param page_count Number of pages to reserve.
 * @return Virtual address of the reserved range, or NULL on failure.
 */
void *kernel_vmm_reserve_pages(uint32_t page_count);

/**
 * @brief Maps physical frames under pages a reservation holds, so that they can be read and written.
 *
 * @details Every page from @p address must be reserved (kernel_vmm_reserve_pages) and not mapped yet; a commit that
 *          fails, out of frames or of page tables, unmaps and frees what it mapped, so that the pages stay as they
 *          were. kernel_vmm_free_pages gives back a reservation whatever part of it is committed.
 *
 * @param address    First page, page-aligned, of the dynamic region.
 * @param page_count Pages to commit.
 * @return Whether every page is now mapped; false, and none of them mapped, when a page is not reserved, is mapped
 *         already, or a frame cannot be had.
 */
bool kernel_vmm_commit_pages(void *address, uint32_t page_count);

/**
 * @brief Reserve a FIXED range of virtual pages without mapping them.
 *
 * @param virt Start virtual address (must be page-aligned).
 * @param page_count Number of pages to reserve.
 * @return true if reserved successfully, false if already in use or out of range.
 */
bool kernel_vmm_reserve_at(void *virt, uint32_t page_count);

/**
 * @brief Free a range of virtual pages (and their physical frames if mapped).
 *
 * @details The run is unmapped with one TLB shootdown, and its frames go back to the physical memory
 *          manager only once every CPU has acknowledged it (paging_unmap_range).
 *
 * @param ptr Virtual address to free.
 * @param page_count Number of pages to free.
 */
void kernel_vmm_free_pages(void *ptr, uint32_t page_count);

/**
 * @brief Maps a device's memory window into a free run of kernel virtual pages, writable, with the
 *        memory type its frames decide: uncached for a device's registers.
 *
 * @details Every window but a write-combining one takes the memory type of its frames, never of its
 *          kind, so that no page has two memory types (Intel SDM vol. 3, §14.12.4): a page the kernel's map of physical
 * memory holds, the first MiB among them, takes that map's write-back type, and the MTRRs decide its effective type;
 * any other page is write-back when the first 64 entries of the boot memory map call it RAM, ACPI reclaimable or ACPI
 * NVS memory, or call it reserved and the memory type range registers say write-back over it, as Linux maps ACPI
 * memory, and uncached otherwise. A device's registers usually lie where no entry reaches, or in reserved memory the
 * registers leave uncached, so they are cache-disabled and write-through: a cached read would return whatever the line
 * held when it was filled, which for a status register is the answer to a question nobody asked. A frame inside a range
 * kernel_vmm_declare_uncached_range declared is uncached whatever the registers say over it, as the PCI Express
 * configuration space is, which SeaBIOS leaves write-back on q35 at 0xB0000000 (#58). A window that reaches usable RAM
 * past the first MiB is refused and counted, as Linux refuses ioremap on System RAM: those frames belong to the
 * physical memory manager. Registers the map calls ACPI reclaimable or NVS memory are mapped, write-back. A window that
 * cannot be mapped whole is given back without freeing its frames, as kernel_vmm_unmap_device_window does.
 *
 * @param physical_base Physical address of the window, as its base address register gives it.
 * @param size          Window length in bytes.
 * @return The virtual address of @p physical_base, its offset within its page kept, or 0, as when the
 *         window's last byte would lie past 4 GiB or the window reaches usable RAM past the first MiB.
 */
uint32_t kernel_vmm_map_device_window(uint32_t physical_base, uint32_t size);

#define KERNEL_VMM_MAX_UNCACHED_RANGES                                                                                 \
    16u /**< Ranges kernel_vmm_declare_uncached_range keeps: one per ECAM window an MCFG reading keeps. */

/**
 * @brief Declares a range of physical memory that every window maps uncached, whatever the memory type range
 *        registers say over it, such as the PCI Express configuration space.
 *
 * @details Declared before anything maps the range, so that no page of it has two memory types; a frame the
 *          kernel's map of physical memory holds keeps that map's type.
 *
 * @param physical_base Physical address of the range's first byte.
 * @param size          Range length in bytes.
 * @return false when @p size is 0, the range ends past 4 GiB, or KERNEL_VMM_MAX_UNCACHED_RANGES are declared
 *         already.
 */
bool kernel_vmm_declare_uncached_range(uint64_t physical_base, uint64_t size);

/**
 * @brief Maps a device's memory written in long runs and seldom read, such as a framebuffer, into a free run of kernel
 *        virtual pages, writable, whose stores are combined.
 *
 * @details The window is mapped whole or refused, so that no address of it faults. Its pages combine writes, whatever
 *          memory type a device window would give their frames, or write through on a processor without a page
 *          attribute table (page_attribute_table.h). As in every window, a page the kernel's map of physical memory
 *          holds keeps that map's type, and one kernel_vmm_declare_uncached_range declared is uncached. The caller
 *          makes sure that no device window maps the same frames, which would give them two memory types.
 *          kernel_vmm_unmap_device_window gives it back.
 *
 * @param physical_base Physical address of the window, on the 64 bits a bootloader or a base address register gives.
 * @param size          Window length in bytes.
 * @return The virtual address of @p physical_base, its offset within its page kept, or 0 when the window's last byte
 *         would lie past 4 GiB, the window reaches usable RAM past the first MiB, no run of free pages holds it, or a
 *         page table cannot be had.
 */
uint32_t kernel_vmm_map_write_combining_window(uint64_t physical_base, uint64_t size);

/**
 * @brief Unmaps a window kernel_vmm_map_device_window or kernel_vmm_map_write_combining_window gave, and frees none
 *        of its frames.
 *
 * @details The frames are the device's registers, not memory the physical memory manager handed
 *          out: kernel_vmm_free_pages would give them to it, and the next allocation would land on
 *          the device.
 *
 * @param window The address the mapping returned.
 * @param size   The size it was given.
 */
void kernel_vmm_unmap_device_window(uint32_t window, uint32_t size);

/**
 * @brief Maps memory the firmware wrote, such as its ACPI tables, into a free run of kernel virtual
 *        pages, read-only, with the memory type its frames decide.
 *
 * @details Read-only, since the kernel has no reason to write what the firmware describes. Its memory
 *          type is the one kernel_vmm_map_device_window gives the same frames: cached for RAM, ACPI
 *          reclaimable and ACPI NVS memory, in the kernel's map of physical memory and for a table in
 *          reserved memory the memory type range registers call write-back, as SeaBIOS leaves its
 *          tables; uncached for a table in reserved memory under any other type or where none of the
 *          first 64 entries of the boot memory map reaches, so that an AML region on the same page
 *          gives it no second type. It does not rely on the frames lying where
 *          the kernel's own mapping of physical memory reaches, and its frames are never handed to the
 *          physical memory manager.
 *
 * @param physical_base Physical address of the first byte.
 * @param size          Length in bytes.
 * @return The virtual address of @p physical_base, its offset within its page kept, or 0, as when the
 *         window's last byte would lie past 4 GiB.
 */
uint32_t kernel_vmm_map_firmware_window(uint32_t physical_base, uint32_t size);

/**
 * @brief Unmaps a window kernel_vmm_map_firmware_window gave, and frees none of its frames.
 *
 * @param window The address kernel_vmm_map_firmware_window returned.
 * @param size   The size it was given.
 */
void kernel_vmm_unmap_firmware_window(uint32_t window, uint32_t size);

/**
 * @brief Maps memory the firmware writes too, such as its ACPI NVS variables, into a free run of
 *        kernel virtual pages, writable, with the memory type its frames decide.
 *
 * @details The memory type of a firmware window on the same frames, cached for memory; writable,
 *          since AML stores to them. kernel_vmm_unmap_firmware_window takes it back.
 *
 * @param physical_base Physical address of the first byte.
 * @param size          Length in bytes.
 * @return The virtual address of @p physical_base, its offset within its page kept, or 0, as when the
 *         window's last byte would lie past 4 GiB.
 */
uint32_t kernel_vmm_map_firmware_writable_window(uint32_t physical_base, uint32_t size);

/**
 * @brief Freed runs that had at least one page mapped, each unmapped with one TLB shootdown.
 * @return The count since boot.
 */
uint32_t kernel_vmm_get_unmapped_range_count(void);

/**
 * @brief Device windows refused because they reach usable RAM past the first MiB.
 * @return The count since boot.
 */
uint32_t kernel_vmm_get_device_windows_refused_count(void);

#endif /* !KERNEL_MEMORY_VMM_H_ */
