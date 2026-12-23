#include <kernel/boot/multiboot_info.h>
#include <kernel/cpu/page_attribute_table.h>
#include <kernel/cpu/paging.h>
#include <kernel/drivers/framebuffer.h>
#include <kernel/testing/test.h>

KERNEL_TEST_SUITE(framebuffer, KERNEL_TEST_STAGE_BOOTED);

#define FRAMEBUFFER_TEST_AVAILABLE_FLAG (1u << 12) /**< The Multiboot flag that says a framebuffer is described. */
#define FRAMEBUFFER_TEST_DIRECT_COLOR   1u         /**< The Multiboot type of a framebuffer of red, green and blue. */

extern MultibootInfo_t *multiboot_info;

/**
 * @brief Every page of the screen's memory, to the last byte of its last row, is mapped on the frame that follows the
 *        last, and combines writes.
 *
 * @details The driver mapped the first 4 MiB and said nothing of the rest: a 1920x1080 screen faulted halfway (#924).
 */
KERNEL_TEST(every_page_of_the_screen_is_mapped_and_combines_writes)
{
    if (!framebuffer_available())
    {
        kernel_test_skip(test, "no framebuffer");
        return;
    }

    const framebuffer_info_t *const info = framebuffer_get_info();
    const uint32_t first = PAGE_ALIGN_DOWN((uint32_t) (uintptr_t) info->buffer);
    const uint32_t last = PAGE_ALIGN_DOWN((uint32_t) (uintptr_t) info->buffer + info->pitch * info->height - 1u);
    const uint32_t pages = (last - first) / PAGE_SIZE + 1u;
    const uint32_t combines = page_attribute_table_is_available() ? 1u : 0u;
    uint32_t mapped = 0u;
    uint32_t combining = 0u;

    for (uint32_t page = 0u; page < pages; ++page)
    {
        PageTableEntry_t entry;

        if (!paging_get_page_table_entry(first + page * PAGE_SIZE, &entry) ||
            (uint32_t) entry.page_frame_base != (info->physical_addr >> 12u) + page)
            continue;
        ++mapped;
        if (entry.page_attribute_table == combines && entry.write_through == 1u - combines && !entry.cache_disable)
            ++combining;
    }
    kernel_test_check(test, mapped == pages, "every page of the screen is mapped on its own frame");
    kernel_test_check(test, combining == pages, "and combines writes, or writes through without the table");
    kernel_test_measure(test, "pages", pages);
    kernel_test_measure(test, "mapped", mapped);
}

/**
 * @brief Whether framebuffer_init refuses a 1920-pixel wide framebuffer of @p height rows at @p address, and keeps
 *        that address and its size for framebuffer_report.
 */
static bool framebuffer_test_is_refused(uint64_t address, uint32_t height)
{
    MultibootInfo_t *const real_info = multiboot_info;
    MultibootInfo_t made_up = {.flags = FRAMEBUFFER_TEST_AVAILABLE_FLAG,
                               .framebuffer_addr = address,
                               .framebuffer_pitch = 1920u * 4u,
                               .framebuffer_width = 1920u,
                               .framebuffer_height = height,
                               .framebuffer_bpp = 32u,
                               .framebuffer_type = FRAMEBUFFER_TEST_DIRECT_COLOR};

    multiboot_info = &made_up;
    const bool initialized = framebuffer_init();
    multiboot_info = real_info;

    const FramebufferRefusal_t *const refusal = framebuffer_get_refusal();

    return !initialized && !framebuffer_available() && refusal->refused && refusal->physical_address == address &&
           refusal->size == 1920ull * 4u * height;
}

/**
 * @brief A framebuffer above 4 GiB is refused, and not mapped at the low 32 bits of its address (#573), and so is one
 *        of no row; the address and the size the boot line gives are the bootloader's.
 *
 * @details The bootloader's description is made up, so the test runs only where the driver has no real one.
 */
KERNEL_TEST(a_framebuffer_above_4_gib_is_refused)
{
    if (framebuffer_available())
    {
        kernel_test_skip(test, "the driver holds the bootloader's framebuffer");
        return;
    }

    kernel_test_check(test, framebuffer_test_is_refused(0x1F0000000ull, 1080u),
                      "one above 4 GiB is refused, with its whole address and its size");
    kernel_test_check(test, framebuffer_test_is_refused(0xE0000000ull, 0u), "one of no row is refused, and reported");
}
