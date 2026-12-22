#include <kernel/cpu/page_attribute_table.h>
#include <kernel/lib/asmutils.h>

#define PAGE_ATTRIBUTE_TABLE_CPUID_FLAG      (1u << 16)      /**< CPUID.01H:EDX's PAT flag. */
#define PAGE_ATTRIBUTE_TABLE_ENTRY_4_FIELD   (0xFFull << 32) /**< PA4, bits 34:32, and the reserved bits above it. */
#define PAGE_ATTRIBUTE_TABLE_ENTRY_4_COMBINE (0x01ull << 32) /**< The write-combining type in PA4. */

bool page_attribute_table_is_available(void)
{
    uint32_t eax = 0u;
    uint32_t ebx = 0u;
    uint32_t ecx = 0u;
    uint32_t edx = 0u;

    asmutils_cpuid(1u, 0u, &eax, &ebx, &ecx, &edx);
    return (edx & PAGE_ATTRIBUTE_TABLE_CPUID_FLAG) != 0u;
}

void page_attribute_table_initialize_on_this_processor(void)
{
    if (!page_attribute_table_is_available())
        return;

    const uint64_t table = asmutils_read_model_specific_register(PAGE_ATTRIBUTE_TABLE_REGISTER);

    asmutils_write_back_and_invalidate_caches();
    asmutils_write_model_specific_register(PAGE_ATTRIBUTE_TABLE_REGISTER,
                                           (table & ~PAGE_ATTRIBUTE_TABLE_ENTRY_4_FIELD) |
                                               PAGE_ATTRIBUTE_TABLE_ENTRY_4_COMBINE);
    asmutils_write_back_and_invalidate_caches();
    asmutils_invalidate_translation_lookaside_buffer();
}
