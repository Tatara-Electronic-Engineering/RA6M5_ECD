#ifndef BOARD_LED_H_
#define BOARD_LED_H_

#include <stdbool.h>
#include "hal_data.h"

/** Logical user LED identifiers mapped to P401 (LED0) and P402 (LED1). */
typedef enum
{
    BOARD_LED0 = 0,
    BOARD_LED1 = 1
} board_led_id_t;

/** Active level for user LEDs (change to BSP_IO_LEVEL_LOW if active-low on board). */
#define BOARD_LED_ACTIVE_LEVEL    (BSP_IO_LEVEL_HIGH)

/** Initialize LED states (both off). */
void board_led_init(void);

/** Set LED state explicitly. */
void board_led_set(board_led_id_t id, bool on);

/** Toggle LED state. */
void board_led_toggle(board_led_id_t id);

#endif /* BOARD_LED_H_ */
