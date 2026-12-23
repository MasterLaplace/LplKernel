#include <kernel/drivers/ps2_controller.h>

#include <kernel/drivers/keyboard.h>
#include <kernel/drivers/ps2_mouse.h>
#include <kernel/lib/asmutils.h>

void personal_system_2_controller_receive_byte(void)
{
    const uint8_t status = asmutils_input_byte(PERSONAL_SYSTEM_2_STATUS_PORT);

    if ((status & PERSONAL_SYSTEM_2_STATUS_OUTPUT_FULL) == 0u)
        return;

    const uint8_t byte = asmutils_input_byte(PERSONAL_SYSTEM_2_DATA_PORT);

    if ((status & PERSONAL_SYSTEM_2_STATUS_FROM_AUX) != 0u)
        personal_system_2_mouse_receive_byte(byte);
    else
        keyboard_receive_scan_code(byte);
}
