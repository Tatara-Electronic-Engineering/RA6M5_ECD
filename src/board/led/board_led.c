#include "board/led/board_led.h"

static bool s_led_state[2] = {false, false};

static bsp_io_port_pin_t board_led_pin(board_led_id_t id)
{
    return (BOARD_LED0 == id) ? LED0 : LED1;
}

void board_led_init(void)
{
    board_led_set(BOARD_LED0, false);
    board_led_set(BOARD_LED1, false);
}

void board_led_set(board_led_id_t id, bool on)
{
    uint32_t idx = (BOARD_LED0 == id) ? 0U : 1U;
    bsp_io_level_t inactive = (BSP_IO_LEVEL_HIGH == BOARD_LED_ACTIVE_LEVEL)
                              ? BSP_IO_LEVEL_LOW
                              : BSP_IO_LEVEL_HIGH;
    bsp_io_level_t level = on ? BOARD_LED_ACTIVE_LEVEL : inactive;

    s_led_state[idx] = on;
    (void) R_IOPORT_PinWrite(&g_ioport_ctrl, board_led_pin(id), level);
}

void board_led_toggle(board_led_id_t id)
{
    uint32_t idx = (BOARD_LED0 == id) ? 0U : 1U;
    board_led_set(id, !s_led_state[idx]);
}
