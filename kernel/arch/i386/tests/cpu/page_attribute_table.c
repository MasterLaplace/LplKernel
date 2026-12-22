#include <kernel/cpu/ap_startup.h>
#include <kernel/cpu/page_attribute_table.h>
#include <kernel/cpu/paging.h>
#include <kernel/drivers/framebuffer.h>
#include <kernel/lib/asmutils.h>
#include <kernel/testing/test.h>

KERNEL_TEST_SUITE(page_attribute_table, KERNEL_TEST_STAGE_BOOTED);

#define PAGE_ATTRIBUTE_TABLE_TEST_POWER_UP_LOW 0x00070406u /**< Entries 0 to 3 as a reset leaves them. */
#define PAGE_ATTRIBUTE_TABLE_TEST_COMBINING    0x01u       /**< The write-combining type. */

extern PageDirectory_t *current_page_directory;

/**
 * @brief Entry 4, which only the PAT bit of a page reaches, combines writes, and the four entries a page reaches
 *        without that bit keep their reset types, so no other mapping changes.
 */
KERNEL_TEST(entry_4_combines_writes_and_the_first_four_are_left_alone)
{
    if (!page_attribute_table_is_available())
    {
        kernel_test_skip(test, "no page attribute table");
        return;
    }

    const uint64_t table = asmutils_read_model_specific_register(PAGE_ATTRIBUTE_TABLE_REGISTER);

    kernel_test_check(test, ((uint32_t) (table >> 32) & 0xFFu) == PAGE_ATTRIBUTE_TABLE_TEST_COMBINING,
                      "entry 4 is write-combining");
    kernel_test_check(test, (uint32_t) table == PAGE_ATTRIBUTE_TABLE_TEST_POWER_UP_LOW, "entries 0 to 3 are untouched");
}

/**
 * @brief The first and the last page of the framebuffer select entry 4.
 */
KERNEL_TEST(the_framebuffer_pages_combine_writes)
{
    if (!page_attribute_table_is_available() || !framebuffer_available())
    {
        kernel_test_skip(test, "no page attribute table or no framebuffer");
        return;
    }

    const framebuffer_info_t *info = framebuffer_get_info();
    const uint32_t first = (uint32_t) info->buffer;
    const uint32_t last = first + info->pitch * info->height - 1u;
    const PageDirectoryEntry_t *directory_entry = &current_page_directory->entries[first >> 22];
    const PageTable_t *table = (const PageTable_t *) ((directory_entry->page_table_base << 12) + 0xC0000000u);

    for (uint32_t address = first;; address = last)
    {
        const PageTableEntry_t *page = &table->entries[(address >> 12) & 0x3FFu];

        kernel_test_check(test, page->page_attribute_table && !page->write_through && !page->cache_disable,
                          "the page selects entry 4");
        if (address == last)
            break;
    }
}

/**
 * @brief Every application processor holds the table the calling one holds.
 */
KERNEL_TEST(every_processor_holds_the_same_table)
{
    if (!page_attribute_table_is_available() || application_processor_startup_count_control_register_records() == 0u)
    {
        kernel_test_skip(test, "no page attribute table or no second processor");
        return;
    }
    kernel_test_check(test, application_processor_startup_count_page_attribute_table_mismatches() == 0u,
                      "no application processor differs");
}
