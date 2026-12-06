#include "board/debug/board_rtt.h"
#include "vendor/SEGGER_RTT/SEGGER_RTT.h"
#include <stdarg.h>
#include <stdio.h>

void board_rtt_init(void)
{
    SEGGER_RTT_Init();
    /* Never block CPU if RTT Viewer is detached during high-speed acquisition. */
    (void) SEGGER_RTT_SetFlagsUpBuffer(0U, SEGGER_RTT_MODE_NO_BLOCK_SKIP);
}

void board_rtt_printf(const char *p_fmt, ...)
{
    char buf[256];
    va_list args;

    va_start(args, p_fmt);
    int len = vsnprintf(buf, sizeof(buf), p_fmt, args);
    va_end(args);

    if (len > 0)
    {
        uint32_t write_len = ((uint32_t) len < sizeof(buf)) ? (uint32_t) len : (uint32_t) (sizeof(buf) - 1U);
        (void) SEGGER_RTT_Write(0U, buf, write_len);
    }
}

void board_rtt_split_fixed(float      val,
                           uint32_t   scale,
                           bool     * p_neg,
                           uint32_t * p_int_part,
                           uint32_t * p_frac_part)
{
    bool neg = (val < 0.0f);
    float mag = neg ? -val : val;
    uint32_t scaled = (uint32_t) (mag * (float) scale + 0.5f);

    if (NULL != p_neg)
    {
        *p_neg = (neg && (scaled > 0U));
    }
    if (NULL != p_int_part)
    {
        *p_int_part = scaled / scale;
    }
    if (NULL != p_frac_part)
    {
        *p_frac_part = scaled % scale;
    }
}
