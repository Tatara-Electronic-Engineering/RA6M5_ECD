#include "board/dac/board_dac_wave.h"
#include <math.h>

#ifndef BOARD_DAC_PI_F
 #define BOARD_DAC_PI_F    (3.14159265358979f)
#endif

static uint16_t        s_dac_lut[2][BOARD_DAC_LUT_MAX_LEN];
static transfer_info_t s_dac_dtc_info[2] DTC_TRANSFER_INFO_ALIGNMENT;
static uint16_t        s_dac_lut_len[2] = {BOARD_DAC_LUT_MAX_LEN, BOARD_DAC_LUT_MAX_LEN};
static uint32_t        s_pclkd_hz = 100000000U;

static float clamp_f32(float v, float lo, float hi)
{
    if (v < lo)
    {
        return lo;
    }
    if (v > hi)
    {
        return hi;
    }
    return v;
}

static uint16_t volts_to_dac12(float volts)
{
    float v = clamp_f32(volts, 0.0f, BOARD_DAC_VREF_V);
    uint32_t code = (uint32_t) ((v / BOARD_DAC_VREF_V) * 4095.0f + 0.5f);
    if (code > 4095U)
    {
        code = 4095U;
    }
    return (uint16_t) code;
}

static void get_ch_handles(board_dac_ch_t              ch,
                           const dac_instance_t     ** pp_dac,
                           const timer_instance_t   ** pp_gpt,
                           const transfer_instance_t ** pp_dtc)
{
    if (BOARD_DAC_CH0 == ch)
    {
        *pp_dac = &g_dac0;
        *pp_gpt = &g_timer1;
        *pp_dtc = &g_transfer_dac0;
    }
    else
    {
        *pp_dac = &g_dac1;
        *pp_gpt = &g_timer2;
        *pp_dtc = &g_transfer_dac1;
    }
}

static float eval_waveform_norm(board_dac_wave_type_t type, float u, float duty_frac)
{
    switch (type)
    {
        case BOARD_DAC_WAVE_SINE:
        {
            return sinf(2.0f * BOARD_DAC_PI_F * u);
        }

        case BOARD_DAC_WAVE_SQUARE:
        {
            return (u < 0.5f) ? 1.0f : -1.0f;
        }

        case BOARD_DAC_WAVE_TRIANGLE:
        {
            if (duty_frac <= 0.001f)
            {
                /* 0% duty -> falling sawtooth */
                return 1.0f - 2.0f * u;
            }
            if (duty_frac >= 0.999f)
            {
                /* 100% duty -> rising sawtooth */
                return -1.0f + 2.0f * u;
            }
            if (u < duty_frac)
            {
                return -1.0f + 2.0f * (u / duty_frac);
            }
            return 1.0f - 2.0f * ((u - duty_frac) / (1.0f - duty_frac));
        }

        case BOARD_DAC_WAVE_PULSE:
        {
            if (duty_frac <= 0.0001f)
            {
                return -1.0f;
            }
            if (duty_frac >= 0.9999f)
            {
                return 1.0f;
            }
            return (u < duty_frac) ? 1.0f : -1.0f;
        }

        default:
        {
            return 0.0f;
        }
    }
}

static fsp_err_t arm_dtc_repeat(board_dac_ch_t              ch,
                                const dac_instance_t      * p_dac,
                                const transfer_instance_t * p_dtc,
                                uint16_t                    lut_len)
{
    uint32_t idx = (BOARD_DAC_CH0 == ch) ? 0U : 1U;
    dac_instance_ctrl_t * p_dac_ctrl = (dac_instance_ctrl_t *) p_dac->p_ctrl;
    void * p_dadr = (void *) &(p_dac_ctrl->p_reg->DADR[p_dac_ctrl->channel_index]);

    /*
     * Rebuild the full descriptor from scratch before R_DTC_Reconfigure():
     * FSP's r_dtc_block_repeat_initialize() packs (CRAL << 8) | CRAL into length in-place.
     */
    s_dac_dtc_info[idx].transfer_settings_word               = 0U;
    s_dac_dtc_info[idx].transfer_settings_word_b.dest_addr_mode = TRANSFER_ADDR_MODE_FIXED;
    s_dac_dtc_info[idx].transfer_settings_word_b.repeat_area    = TRANSFER_REPEAT_AREA_SOURCE;
    s_dac_dtc_info[idx].transfer_settings_word_b.irq            = TRANSFER_IRQ_END;
    s_dac_dtc_info[idx].transfer_settings_word_b.chain_mode     = TRANSFER_CHAIN_MODE_DISABLED;
    s_dac_dtc_info[idx].transfer_settings_word_b.src_addr_mode  = TRANSFER_ADDR_MODE_INCREMENTED;
    s_dac_dtc_info[idx].transfer_settings_word_b.size           = TRANSFER_SIZE_2_BYTE;
    s_dac_dtc_info[idx].transfer_settings_word_b.mode           = TRANSFER_MODE_REPEAT;
    s_dac_dtc_info[idx].p_src                                   = s_dac_lut[idx];
    s_dac_dtc_info[idx].p_dest                                  = p_dadr;
    s_dac_dtc_info[idx].num_blocks                              = 0U;
    s_dac_dtc_info[idx].length                                  = lut_len;

    return R_DTC_Reconfigure(p_dtc->p_ctrl, &s_dac_dtc_info[idx]);
}

fsp_err_t board_dac_wave_init(void)
{
    fsp_err_t    err;
    timer_info_t info;

    err = R_DAC_Open(&g_dac0_ctrl, &g_dac0_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = R_DAC_Start(&g_dac0_ctrl);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    err = R_DAC_Open(&g_dac1_ctrl, &g_dac1_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = R_DAC_Start(&g_dac1_ctrl);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    err = R_GPT_Open(&g_timer1_ctrl, &g_timer1_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = R_GPT_InfoGet(&g_timer1_ctrl, &info);
    if (FSP_SUCCESS == err)
    {
        s_pclkd_hz = info.clock_frequency;
    }

    err = R_GPT_Open(&g_timer2_ctrl, &g_timer2_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    err = R_DTC_Open(&g_transfer_dac0_ctrl, &g_transfer_dac0_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    err = R_DTC_Open(&g_transfer_dac1_ctrl, &g_transfer_dac1_cfg);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    return FSP_SUCCESS;
}

fsp_err_t board_dac_wave_config(board_dac_ch_t               ch,
                                const board_dac_wave_cfg_t * p_cfg,
                                board_dac_wave_status_t    * p_status)
{
    fsp_err_t                   err;
    const dac_instance_t      * p_dac = NULL;
    const timer_instance_t    * p_gpt = NULL;
    const transfer_instance_t * p_dtc = NULL;

    if (NULL == p_cfg)
    {
        return FSP_ERR_ASSERTION;
    }

    get_ch_handles(ch, &p_dac, &p_gpt, &p_dtc);
    uint32_t idx = (BOARD_DAC_CH0 == ch) ? 0U : 1U;

    (void) R_GPT_Stop(p_gpt->p_ctrl);

    float offset_v = clamp_f32(p_cfg->offset_v, 0.0f, BOARD_DAC_VREF_V);

    /* DC mode when requested frequency is <= 0 Hz. */
    if (p_cfg->freq_hz <= 0.0f)
    {
        err = R_DAC_Write(p_dac->p_ctrl, volts_to_dac12(offset_v));
        if (NULL != p_status)
        {
            p_status->actual_freq_hz      = 0.0f;
            p_status->lut_len             = 1U;
            p_status->timer_period_counts = 0U;
        }
        return err;
    }

    float freq_hz   = clamp_f32(p_cfg->freq_hz, 0.1f, 100000.0f);
    float amp_vpp   = clamp_f32(p_cfg->amp_vpp, 0.0f, BOARD_DAC_VREF_V);
    float duty_frac = clamp_f32(p_cfg->duty_pct, 0.0f, 100.0f) / 100.0f;

    /* Normalize initial phase to [0, 1) cycles. */
    float phase_cycles = fmodf(p_cfg->phase_deg / 360.0f, 1.0f);
    if (phase_cycles < 0.0f)
    {
        phase_cycles += 1.0f;
    }

    /*
     * Adaptive LUT size: keep max 256 points at low/mid frequencies for smooth waveforms,
     * and scale down automatically at high frequencies so DAC update rate <= BOARD_DAC_MAX_UPDATE_HZ.
     */
    uint32_t min_len = (BOARD_DAC_WAVE_SQUARE == p_cfg->type) ? 4U : 6U;
    uint32_t lut_len = (uint32_t) (BOARD_DAC_MAX_UPDATE_HZ / freq_hz);
    if (lut_len > BOARD_DAC_LUT_MAX_LEN)
    {
        lut_len = BOARD_DAC_LUT_MAX_LEN;
    }
    if (lut_len < min_len)
    {
        lut_len = min_len;
    }

    uint32_t min_period_counts = (uint32_t) ((double) s_pclkd_hz / (double) BOARD_DAC_MAX_UPDATE_HZ + 0.5);
    if (min_period_counts < 2U)
    {
        min_period_counts = 2U;
    }

    double exact_counts = (double) s_pclkd_hz / ((double) freq_hz * (double) lut_len);
    uint32_t period_counts = (uint32_t) (exact_counts + 0.5);
    if (period_counts < min_period_counts)
    {
        period_counts = min_period_counts;
    }

    for (uint32_t i = 0U; i < lut_len; i++)
    {
        float u = ((float) i / (float) lut_len) + phase_cycles;
        if (u >= 1.0f)
        {
            u -= 1.0f;
        }
        float norm  = eval_waveform_norm(p_cfg->type, u, duty_frac);
        float volts = offset_v + 0.5f * amp_vpp * norm;
        s_dac_lut[idx][i] = volts_to_dac12(volts);
    }

    s_dac_lut_len[idx] = (uint16_t) lut_len;

    err = arm_dtc_repeat(ch, p_dac, p_dtc, (uint16_t) lut_len);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    err = R_GPT_PeriodSet(p_gpt->p_ctrl, period_counts);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    /* Preload sample 0 immediately so output starts cleanly before first GPT overflow. */
    (void) R_DAC_Write(p_dac->p_ctrl, s_dac_lut[idx][0]);
    (void) R_GPT_Reset(p_gpt->p_ctrl);
    err = R_GPT_Start(p_gpt->p_ctrl);

    if (NULL != p_status)
    {
        p_status->actual_freq_hz      = (float) ((double) s_pclkd_hz / ((double) period_counts * (double) lut_len));
        p_status->lut_len             = (uint16_t) lut_len;
        p_status->timer_period_counts = period_counts;
    }

    return err;
}

fsp_err_t board_dac_wave_stop(board_dac_ch_t ch)
{
    const dac_instance_t      * p_dac = NULL;
    const timer_instance_t    * p_gpt = NULL;
    const transfer_instance_t * p_dtc = NULL;

    get_ch_handles(ch, &p_dac, &p_gpt, &p_dtc);
    FSP_PARAMETER_NOT_USED(p_dac);
    FSP_PARAMETER_NOT_USED(p_dtc);

    return R_GPT_Stop(p_gpt->p_ctrl);
}

fsp_err_t board_dac_wave_sync_start(void)
{
    fsp_err_t err;

    (void) R_GPT_Stop(&g_timer1_ctrl);
    (void) R_GPT_Stop(&g_timer2_ctrl);

    err = arm_dtc_repeat(BOARD_DAC_CH0, &g_dac0, &g_transfer_dac0, s_dac_lut_len[0]);
    if (FSP_SUCCESS != err)
    {
        return err;
    }
    err = arm_dtc_repeat(BOARD_DAC_CH1, &g_dac1, &g_transfer_dac1, s_dac_lut_len[1]);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    (void) R_GPT_Reset(&g_timer1_ctrl);
    (void) R_GPT_Reset(&g_timer2_ctrl);

    (void) R_GPT_Start(&g_timer1_ctrl);
    err = R_GPT_Start(&g_timer2_ctrl);

    return err;
}
