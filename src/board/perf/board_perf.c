#include "board/perf/board_perf.h"
#include "bsp_api.h"

void board_perf_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
}

uint32_t board_perf_cycles(void)
{
    return DWT->CYCCNT;
}

float board_perf_cycles_to_us(uint32_t cycles)
{
    return ((float) cycles * 1.0e6f) / (float) SystemCoreClock;
}
