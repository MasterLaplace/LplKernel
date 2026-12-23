#include <kernel/cpu/isr.h>
#include <kernel/cpu/pic.h>
#include <kernel/drivers/keyboard.h>
#include <kernel/drivers/ps2_controller.h>
#include <kernel/drivers/ps2_mouse.h>
#include <kernel/lib/asmutils.h>
#include <kernel/testing/test.h>

KERNEL_TEST_SUITE(ps2_controller, KERNEL_TEST_STAGE_BOOTED);

#define PS2_CONTROLLER_TEST_PUT_KEYBOARD_BYTE 0xD2u /**< The next byte written comes back as the keyboard's. */
#define PS2_CONTROLLER_TEST_PUT_MOUSE_BYTE    0xD3u /**< The next byte written comes back as the mouse's. */

#define PS2_CONTROLLER_TEST_KEYBOARD_VECTOR (PIC_VECTOR_OFFSET_MASTER + 1u)
#define PS2_CONTROLLER_TEST_MOUSE_VECTOR    (PIC_VECTOR_OFFSET_SLAVE + 4u)

#define PS2_CONTROLLER_TEST_ESCAPE_PRESSED 0x01u /**< Also a mouse that moved by one. */
#define PS2_CONTROLLER_TEST_X_PRESSED      0x2Du
#define PS2_CONTROLLER_TEST_X_RELEASED     0xADu

#define PS2_CONTROLLER_TEST_SPIN_BUDGET 100000u

/**
 * @brief Waits, within a budget, until the status port shows @p expected under @p mask.
 */
static bool ps2_controller_test_wait(uint8_t mask, uint8_t expected)
{
    for (uint32_t budget = PS2_CONTROLLER_TEST_SPIN_BUDGET; budget != 0u; --budget)
    {
        if ((asmutils_input_byte(PERSONAL_SYSTEM_2_STATUS_PORT) & mask) == expected)
            return true;
    }
    return false;
}

/**
 * @brief Makes the controller hold @p byte, as sent by the device @p command names. Interrupts are disabled.
 */
static bool ps2_controller_test_put(uint8_t command, uint8_t byte)
{
    const uint8_t origin = command == PS2_CONTROLLER_TEST_PUT_MOUSE_BYTE ? PERSONAL_SYSTEM_2_STATUS_FROM_AUX : 0u;

    if (!ps2_controller_test_wait(PERSONAL_SYSTEM_2_STATUS_OUTPUT_FULL | PERSONAL_SYSTEM_2_STATUS_INPUT_FULL, 0u))
        return false;
    asmutils_output_byte(PERSONAL_SYSTEM_2_COMMAND_PORT, command);
    if (!ps2_controller_test_wait(PERSONAL_SYSTEM_2_STATUS_INPUT_FULL, 0u))
        return false;
    asmutils_output_byte(PERSONAL_SYSTEM_2_DATA_PORT, byte);
    return ps2_controller_test_wait(PERSONAL_SYSTEM_2_STATUS_OUTPUT_FULL | PERSONAL_SYSTEM_2_STATUS_FROM_AUX,
                                    PERSONAL_SYSTEM_2_STATUS_OUTPUT_FULL | origin);
}

static void ps2_controller_test_interrupt(uint8_t vector) { interrupt_service_routine_get_handler(vector)(NULL); }

static void ps2_controller_test_drain(void)
{
    PersonalSystem2MousePacket_t packet;
    char character = 0;

    while (keyboard_try_pop_char(&character))
        ;
    while (personal_system_2_mouse_try_pop_packet(&packet))
        ;
}

/**
 * @brief A mouse byte announced on the keyboard's line goes to the mouse and presses no key.
 *
 * @details A PC raised both lines for each byte of its pointer, the keyboard's first: a movement of one was read as
 *          Escape, which left the client (#938).
 */
KERNEL_TEST(a_mouse_byte_on_the_keyboard_line_presses_no_key)
{
    if (!personal_system_2_mouse_is_present())
    {
        kernel_test_skip(test, "no PS/2 mouse");
        return;
    }

    const uint32_t flags = asmutils_save_flags_and_disable_interrupts();
    char character = 0;

    ps2_controller_test_drain();

    const uint32_t mouse_bytes = personal_system_2_mouse_get_pending_byte_count();
    const bool put = ps2_controller_test_put(PS2_CONTROLLER_TEST_PUT_MOUSE_BYTE, PS2_CONTROLLER_TEST_ESCAPE_PRESSED);

    if (put)
        ps2_controller_test_interrupt(PS2_CONTROLLER_TEST_KEYBOARD_VECTOR);

    const uint32_t keys = keyboard_get_pending_char_count();
    const uint32_t received = personal_system_2_mouse_get_pending_byte_count() - mouse_bytes;

    (void) keyboard_try_pop_char(&character);
    ps2_controller_test_drain();
    asmutils_restore_flags(flags);

    if (!put)
    {
        kernel_test_skip(test, "the controller does not hand back a byte written as the mouse's");
        return;
    }
    kernel_test_check(test, keys == 0u, "no key is pressed");
    kernel_test_check(test, received == 1u, "the mouse receives its byte");
    kernel_test_measure_hexadecimal(test, "character", (uint8_t) character);
}

/**
 * @brief A key announced on the mouse's line goes to the keyboard, and a line that finds the controller empty reads
 *        nothing.
 */
KERNEL_TEST(a_key_on_the_mouse_line_is_typed_once)
{
    if (!personal_system_2_mouse_is_present())
    {
        kernel_test_skip(test, "no PS/2 mouse");
        return;
    }

    const uint32_t flags = asmutils_save_flags_and_disable_interrupts();
    char character = 0;

    ps2_controller_test_drain();

    const uint32_t mouse_bytes = personal_system_2_mouse_get_pending_byte_count();
    const bool pressed = ps2_controller_test_put(PS2_CONTROLLER_TEST_PUT_KEYBOARD_BYTE, PS2_CONTROLLER_TEST_X_PRESSED);

    if (pressed)
        ps2_controller_test_interrupt(PS2_CONTROLLER_TEST_MOUSE_VECTOR);

    const uint32_t keys = keyboard_get_pending_char_count();

    if (pressed)
        ps2_controller_test_interrupt(PS2_CONTROLLER_TEST_KEYBOARD_VECTOR);

    const uint32_t keys_once_empty = keyboard_get_pending_char_count();
    const uint32_t received = personal_system_2_mouse_get_pending_byte_count() - mouse_bytes;

    (void) keyboard_try_pop_char(&character);
    if (ps2_controller_test_put(PS2_CONTROLLER_TEST_PUT_KEYBOARD_BYTE, PS2_CONTROLLER_TEST_X_RELEASED))
        ps2_controller_test_interrupt(PS2_CONTROLLER_TEST_KEYBOARD_VECTOR);
    ps2_controller_test_drain();
    asmutils_restore_flags(flags);

    if (!pressed)
    {
        kernel_test_skip(test, "the controller does not hand back a byte written as the keyboard's");
        return;
    }
    kernel_test_check(test, keys == 1u, "the key is typed");
    kernel_test_check(test, character == 'x', "it is the key that was pressed");
    kernel_test_check(test, keys_once_empty == 1u,
                      "the keyboard's line then finds the controller empty and types nothing");
    kernel_test_check(test, received == 0u, "the mouse receives nothing");
}
