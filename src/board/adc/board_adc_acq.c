#include "board/adc/board_adc_acq.h"

static uint16_t s_adc_ch0_buf[BOARD_ADC_SAMPLE_COUNT];
static uint16_t s_adc_ch1_buf[BOARD_ADC_SAMPLE_COUNT];

static volatile bool s_ch0_done = false;
static volatile bool s_ch1_done = false;

static void const volatile * sp_adc0_addr = NULL;
static void const volatile * sp_adc1_addr = NULL;
static float        s_actual_fs_hz = (float) BOARD_ADC_DEFAULT_FS_HZ;

void g_adc0_callback(adc_callback_args_t * p_args)
{
    if ((NULL != p_args) && (ADC_EVENT_SCAN_COMPLETE == p_args->event))
    {
        /* Stop ADC0 hardware trigger acceptance immediately after 10,000 samples. */
        (void) R_ADC_ScanStop(&g_adc0_ctrl);
        s_ch0_done = true;

        if (s_ch1_done)
        {
            (void) R_GPT_Stop(&g_timer0_ctrl);
        }
    }
}

void g_adc1_callback(adc_callback_args_t * p_args)
{
    if ((NULL != p_args) && (ADC_EVENT_SCAN_COMPLETE == p_args->event))
    {
        /* Stop ADC1 hardware trigger acceptance immediately after 10,000 samples. */
        (void) R_ADC_ScanStop(&g_adc1_ctrl);
        s_ch1_done = true;

        if (s_ch0_done)
        {
            (void) R_GPT_Stop(&g_timer0_ctrl);
        }
    }
}

fsp_err_t board_adc_acq_init(uint32_t sample_rate_hz, float * p_actual_fs_hz)
{
    fsp_err_t    err;
    timer_info_t timer_info;
    adc_info_t   adc_info;

    if (0U == sample_rate_hz)
    {
        sample_rate_hz = BOARD_ADC_DEFAULT_FS_HZ;
    }

    /* 1. Open and enable ELC so GPT0 overflow drives ADC0 & ADC1 simultaneously. */
    err = R_ELC_Open(&g_elc_ctrl, &g_elc_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = R_ELC_Enable(&g_elc_ctrl);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    /* 2. Open GPT0 (keep stopped) and compute exact period counts from PCLKD. */
    err = R_GPT_Open(&g_timer0_ctrl, &g_timer0_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = R_GPT_InfoGet(&g_timer0_ctrl, &timer_info);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    uint32_t period_counts = (uint32_t) (((uint64_t) timer_info.clock_frequency + (sample_rate_hz / 2U)) / sample_rate_hz);
    if (period_counts < 2U)
    {
        period_counts = 2U;
    }
    err = R_GPT_PeriodSet(&g_timer0_ctrl, period_counts);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    s_actual_fs_hz = (float) timer_info.clock_frequency / (float) period_counts;
    if (NULL != p_actual_fs_hz)
    {
        *p_actual_fs_hz = s_actual_fs_hz;
    }

    /* 3. Open and configure ADC0 & ADC1, then cache their ADDR register pointers for DTC. */
    err = R_ADC_Open(&g_adc0_ctrl, &g_adc0_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = R_ADC_ScanCfg(&g_adc0_ctrl, &g_adc0_channel_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = R_ADC_InfoGet(&g_adc0_ctrl, &adc_info);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    sp_adc0_addr = adc_info.p_address;

    err = R_ADC_Open(&g_adc1_ctrl, &g_adc1_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = R_ADC_ScanCfg(&g_adc1_ctrl, &g_adc1_channel_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = R_ADC_InfoGet(&g_adc1_ctrl, &adc_info);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    sp_adc1_addr = adc_info.p_address;

    /* 4. Open DTC instances (activated on each R_DTC_Reset in board_adc_acq_start). */
    err = R_DTC_Open(&g_transfer_adc0_ctrl, &g_transfer_adc0_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = R_DTC_Open(&g_transfer_adc1_ctrl, &g_transfer_adc1_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    return FSP_SUCCESS;
}

fsp_err_t board_adc_acq_start(void)
{
    fsp_err_t err;

    /* Ensure timer and ADCs are quiescent before re-arming DTC. */
    (void) R_GPT_Stop(&g_timer0_ctrl);
    (void) R_ADC_ScanStop(&g_adc0_ctrl);
    (void) R_ADC_ScanStop(&g_adc1_ctrl);

    s_ch0_done = false;
    s_ch1_done = false;

    err = R_DTC_Reset(&g_transfer_adc0_ctrl, (void const *) sp_adc0_addr, s_adc_ch0_buf, BOARD_ADC_SAMPLE_COUNT);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = R_DTC_Reset(&g_transfer_adc1_ctrl, (void const *) sp_adc1_addr, s_adc_ch1_buf, BOARD_ADC_SAMPLE_COUNT);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    /* Arm both ADCs to wait for synchronous ELC trigger from GPT0 overflow. */
    err = R_ADC_ScanStart(&g_adc0_ctrl);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = R_ADC_ScanStart(&g_adc1_ctrl);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    (void) R_GPT_Reset(&g_timer0_ctrl);
    err = R_GPT_Start(&g_timer0_ctrl);

    return err;
}

bool board_adc_acq_is_done(void)
{
    return (s_ch0_done && s_ch1_done);
}

const uint16_t * board_adc_acq_get_ch0(void)
{
    return s_adc_ch0_buf;
}

const uint16_t * board_adc_acq_get_ch1(void)
{
    return s_adc_ch1_buf;
}

float board_adc_acq_get_fs_hz(void)
{
    return s_actual_fs_hz;
}
