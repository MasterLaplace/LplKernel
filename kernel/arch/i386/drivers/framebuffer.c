#include <kernel/boot/multiboot_info.h>
#include <kernel/config.h>
#include <kernel/drivers/framebuffer.h>
#include <kernel/memory/vmm.h>
#include <stddef.h>

_Static_assert(offsetof(MultibootInfo_t, direct_color_t) == 112u,
               "the colour layout is read at offset 112, where GRUB writes it");

/** Global framebuffer state. */
static framebuffer_info_t fb_info = {0};

/**
 * @brief A framebuffer the bootloader handed over and the driver could not map whole.
 */
typedef struct FramebufferRefusal {
    uint64_t physical_address; /**< Where the bootloader says it starts. */
    uint64_t size;             /**< Its length in bytes, 0 while none was refused. */
} FramebufferRefusal_t;

static FramebufferRefusal_t framebuffer_refusal = {0};

/** Multiboot info handed over by the bootloader. */
extern MultibootInfo_t *multiboot_info;

bool framebuffer_init(void)
{
    if (fb_info.initialized)
    {
        return true;
    }

    if (multiboot_info == NULL)
    {
        return false;
    }

    if (!(multiboot_info->flags & (1 << 12)))
    {
        return false;
    }

    if (multiboot_info->framebuffer_type != 1)
    {
        return false;
    }

    if (multiboot_info->framebuffer_bpp != 32)
    {
        return false;
    }

    fb_info.physical_addr = (uint32_t) multiboot_info->framebuffer_addr;
    fb_info.width = multiboot_info->framebuffer_width;
    fb_info.height = multiboot_info->framebuffer_height;
    fb_info.pitch = multiboot_info->framebuffer_pitch;
    fb_info.bpp = multiboot_info->framebuffer_bpp;

    fb_info.red_pos = multiboot_info->direct_color_t.framebuffer_red_field_position;
    fb_info.red_mask = multiboot_info->direct_color_t.framebuffer_red_mask_size;
    if (fb_info.red_mask == 0)
        fb_info.red_mask = 8;

    fb_info.green_pos = multiboot_info->direct_color_t.framebuffer_green_field_position;
    fb_info.green_mask = multiboot_info->direct_color_t.framebuffer_green_mask_size;
    if (fb_info.green_mask == 0)
        fb_info.green_mask = 8;

    fb_info.blue_pos = multiboot_info->direct_color_t.framebuffer_blue_field_position;
    fb_info.blue_mask = multiboot_info->direct_color_t.framebuffer_blue_mask_size;
    if (fb_info.blue_mask == 0)
        fb_info.blue_mask = 8;

    const uint64_t physical_address = multiboot_info->framebuffer_addr;
    const uint64_t size = (uint64_t) fb_info.pitch * fb_info.height;

    fb_info.buffer = (uint32_t *) (uintptr_t) kernel_vmm_map_write_combining_window(physical_address, size);
    if (fb_info.buffer == NULL)
    {
        framebuffer_refusal = (FramebufferRefusal_t){.physical_address = physical_address, .size = size};
        return false;
    }

    fb_info.initialized = true;
    return true;
}

void framebuffer_report(Serial_t *serial)
{
    if (fb_info.initialized)
    {
        serial_write_string(serial, "[" KERNEL_SYSTEM_STRING "]: framebuffer initialized successfully!\n");
        return;
    }
    if (framebuffer_refusal.size != 0u)
    {
        serial_write_string(serial, "[" KERNEL_SYSTEM_STRING "]: framebuffer refused, it cannot be mapped: base=");
        serial_write_hex64(serial, framebuffer_refusal.physical_address);
        serial_write_string(serial, " size=");
        serial_write_hex64(serial, framebuffer_refusal.size);
        serial_write_string(serial, "\n");
    }
    serial_write_string(serial, "[" KERNEL_SYSTEM_STRING "]: no linear framebuffer available (text mode)\n");
}

bool framebuffer_available(void) { return fb_info.initialized; }

const framebuffer_info_t *framebuffer_get_info(void) { return &fb_info; }

uint32_t framebuffer_color_to_pixel(color_t color)
{
    if (!fb_info.initialized)
    {
        return 0;
    }

    uint32_t pixel = 0;
    pixel |= ((uint32_t) color.r) << fb_info.red_pos;
    pixel |= ((uint32_t) color.g) << fb_info.green_pos;
    pixel |= ((uint32_t) color.b) << fb_info.blue_pos;

    return pixel;
}

void framebuffer_put_pixel(uint32_t x, uint32_t y, color_t color)
{
    if (!fb_info.initialized)
    {
        return;
    }

    if (x >= fb_info.width || y >= fb_info.height)
    {
        return;
    }

    uint32_t offset = y * (fb_info.pitch / 4) + x;

    fb_info.buffer[offset] = framebuffer_color_to_pixel(color);
}

color_t framebuffer_get_pixel(uint32_t x, uint32_t y)
{
    color_t color = {0, 0, 0, 255};

    if (!fb_info.initialized)
    {
        return color;
    }

    if (x >= fb_info.width || y >= fb_info.height)
    {
        return color;
    }

    uint32_t offset = y * (fb_info.pitch / 4) + x;
    uint32_t pixel = fb_info.buffer[offset];

    color.r = (pixel >> fb_info.red_pos) & ((1 << fb_info.red_mask) - 1);
    color.g = (pixel >> fb_info.green_pos) & ((1 << fb_info.green_mask) - 1);
    color.b = (pixel >> fb_info.blue_pos) & ((1 << fb_info.blue_mask) - 1);

    return color;
}

void framebuffer_clear(color_t color)
{
    if (!fb_info.initialized)
    {
        return;
    }

    uint32_t pixel = framebuffer_color_to_pixel(color);
    uint32_t total_pixels = fb_info.width * fb_info.height;

    for (uint32_t i = 0; i < total_pixels; i++)
    {
        fb_info.buffer[i] = pixel;
    }
}

void framebuffer_draw_hline(uint32_t x1, uint32_t x2, uint32_t y, color_t color)
{
    if (!fb_info.initialized)
    {
        return;
    }

    if (x1 > x2)
    {
        uint32_t tmp = x1;
        x1 = x2;
        x2 = tmp;
    }

    if (y >= fb_info.height)
    {
        return;
    }
    if (x2 >= fb_info.width)
    {
        x2 = fb_info.width - 1;
    }

    uint32_t pixel = framebuffer_color_to_pixel(color);
    uint32_t offset = y * (fb_info.pitch / 4) + x1;

    for (uint32_t x = x1; x <= x2; x++)
    {
        fb_info.buffer[offset++] = pixel;
    }
}

void framebuffer_draw_vline(uint32_t x, uint32_t y1, uint32_t y2, color_t color)
{
    if (!fb_info.initialized)
    {
        return;
    }

    if (y1 > y2)
    {
        uint32_t tmp = y1;
        y1 = y2;
        y2 = tmp;
    }

    if (x >= fb_info.width)
    {
        return;
    }
    if (y2 >= fb_info.height)
    {
        y2 = fb_info.height - 1;
    }

    uint32_t pixel = framebuffer_color_to_pixel(color);
    uint32_t pitch_in_dwords = fb_info.pitch / 4;

    for (uint32_t y = y1; y <= y2; y++)
    {
        fb_info.buffer[y * pitch_in_dwords + x] = pixel;
    }
}

void framebuffer_draw_rect(uint32_t x, uint32_t y, uint32_t width, uint32_t height, color_t color)
{
    if (!fb_info.initialized || width == 0 || height == 0)
    {
        return;
    }

    framebuffer_draw_hline(x, x + width - 1, y, color);
    framebuffer_draw_hline(x, x + width - 1, y + height - 1, color);

    framebuffer_draw_vline(x, y, y + height - 1, color);
    framebuffer_draw_vline(x + width - 1, y, y + height - 1, color);
}

void framebuffer_fill_rect(uint32_t x, uint32_t y, uint32_t width, uint32_t height, color_t color)
{
    if (!fb_info.initialized || width == 0 || height == 0)
    {
        return;
    }

    if (x >= fb_info.width || y >= fb_info.height)
    {
        return;
    }
    if (x + width > fb_info.width)
    {
        width = fb_info.width - x;
    }
    if (y + height > fb_info.height)
    {
        height = fb_info.height - y;
    }

    uint32_t pixel = framebuffer_color_to_pixel(color);
    uint32_t pitch_in_dwords = fb_info.pitch / 4;

    for (uint32_t row = 0; row < height; row++)
    {
        uint32_t offset = (y + row) * pitch_in_dwords + x;
        for (uint32_t col = 0; col < width; col++)
        {
            fb_info.buffer[offset + col] = pixel;
        }
    }
}
