#ifndef BOARD_RTT_H_
#define BOARD_RTT_H_

#include <stdbool.h>
#include <stdint.h>

/** Initialize SEGGER RTT channel 0 in non-blocking skip mode. */
void board_rtt_init(void);

/** Formatted printf output to SEGGER RTT channel 0 (max 256 bytes per call). */
void board_rtt_printf(const char *p_fmt, ...);

/**
 * Split a float into sign, integer part, and fractional digits without requiring _printf_float.
 * Example: board_rtt_split_fixed(-12.345f, 100U, ...) -> neg=true, int_part=12, frac_part=35.
 */
void board_rtt_split_fixed(float      val,
                           uint32_t   scale,
                           bool     * p_neg,
                           uint32_t * p_int_part,
                           uint32_t * p_frac_part);

#endif /* BOARD_RTT_H_ */
