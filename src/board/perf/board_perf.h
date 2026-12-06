#ifndef BOARD_PERF_H_
#define BOARD_PERF_H_

#include <stdint.h>

/** Enable ARM CoreDebug TRC and DWT->CYCCNT cycle counter. */
void board_perf_init(void);

/** Read current DWT->CYCCNT value (runs at ICLK = 200 MHz). */
uint32_t board_perf_cycles(void);

/** Convert cycle delta to microseconds using SystemCoreClock. */
float board_perf_cycles_to_us(uint32_t cycles);

#endif /* BOARD_PERF_H_ */
