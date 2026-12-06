#include "app/app_main.h"
#include "board/adc/board_adc_acq.h"
#include "board/dac/board_dac_wave.h"
#include "board/debug/board_rtt.h"
#include "board/led/board_led.h"
#include "board/perf/board_perf.h"
#include "components/dsp/dsp_fft.h"

/** Set to 1 to dump all 2048 FFT bins (bin,freq_hz,mag_v,phase_deg) over RTT. */
#define APP_RTT_DUMP_ALL_BINS    (0)
#define APP_RTT_TOP_PEAKS        (8U)

static void print_ch_spectrum(const char             * p_name,
                              const dsp_fft_result_t * p_res,
                              float                    fs_hz,
                              uint32_t                 fft_cycles)
{
    bool     neg = false;
    uint32_t i_p = 0U;
    uint32_t f_p = 0U;

    uint32_t dc_i = 0U, dc_f = 0U;
    uint32_t rms_i = 0U, rms_f = 0U;
    uint32_t vpp_i = 0U, vpp_f = 0U;
    uint32_t fft_us_i = 0U, fft_us_f = 0U;

    board_rtt_split_fixed(p_res->dc_v, 1000U, &neg, &dc_i, &dc_f);
    board_rtt_split_fixed(p_res->rms_v, 1000U, &neg, &rms_i, &rms_f);
    board_rtt_split_fixed(p_res->vpp_v, 1000U, &neg, &vpp_i, &vpp_f);
    board_rtt_split_fixed(board_perf_cycles_to_us(fft_cycles), 10U, &neg, &fft_us_i, &fft_us_f);

    board_rtt_printf("[%s] DC=%lu.%03luV  AC_RMS=%lu.%03luV  Vpp=%lu.%03luV  RFFT_4096=%lu.%luus (%lu cyc)\r\n",
                     p_name,
                     (unsigned long) dc_i, (unsigned long) dc_f,
                     (unsigned long) rms_i, (unsigned long) rms_f,
                     (unsigned long) vpp_i, (unsigned long) vpp_f,
                     (unsigned long) fft_us_i, (unsigned long) fft_us_f,
                     (unsigned long) fft_cycles);

    dsp_fft_peak_t peaks[APP_RTT_TOP_PEAKS];
    uint16_t n_peaks = dsp_fft_find_top_peaks(p_res, fs_hz, peaks, APP_RTT_TOP_PEAKS);

    board_rtt_printf("  Top Peaks: # | Bin  | Freq(Hz)  | Mag(Vpk) | Phase(deg)\r\n");
    for (uint16_t k = 0U; k < n_peaks; k++)
    {
        uint32_t fr_i = 0U, fr_f = 0U;
        uint32_t mg_i = 0U, mg_f = 0U;
        bool     ph_neg = false;
        uint32_t ph_i = 0U, ph_f = 0U;

        board_rtt_split_fixed(peaks[k].freq_hz, 10U, &neg, &fr_i, &fr_f);
        board_rtt_split_fixed(peaks[k].mag_v, 1000U, &neg, &mg_i, &mg_f);
        board_rtt_split_fixed(peaks[k].phase_deg, 10U, &ph_neg, &ph_i, &ph_f);

        board_rtt_printf("             %u | %4u | %7lu.%lu |  %lu.%03lu   | %c%3lu.%lu\r\n",
                         (unsigned int) (k + 1U),
                         (unsigned int) peaks[k].bin,
                         (unsigned long) fr_i, (unsigned long) fr_f,
                         (unsigned long) mg_i, (unsigned long) mg_f,
                         ph_neg ? '-' : '+', (unsigned long) ph_i, (unsigned long) ph_f);
    }

#if APP_RTT_DUMP_ALL_BINS
    board_rtt_printf("  --- %s Full Spectrum (bin,freq_hz,mag_v,phase_deg) ---\r\n", p_name);
    for (uint16_t b = 0U; b < p_res->num_bins; b++)
    {
        uint32_t fr_i = 0U, fr_f = 0U;
        uint32_t mg_i = 0U, mg_f = 0U;
        bool     ph_neg = false;
        uint32_t ph_i = 0U, ph_f = 0U;

        float bin_freq = ((float) b * fs_hz) / (float) DSP_FFT_LEN;
        board_rtt_split_fixed(bin_freq, 10U, &neg, &fr_i, &fr_f);
        board_rtt_split_fixed(p_res->p_mag_v[b], 10000U, &neg, &mg_i, &mg_f);
        board_rtt_split_fixed(p_res->p_phase_deg[b], 10U, &ph_neg, &ph_i, &ph_f);

        board_rtt_printf("%u,%lu.%lu,%lu.%04lu,%c%lu.%lu\r\n",
                         (unsigned int) b,
                         (unsigned long) fr_i, (unsigned long) fr_f,
                         (unsigned long) mg_i, (unsigned long) mg_f,
                         ph_neg ? '-' : '+', (unsigned long) ph_i, (unsigned long) ph_f);
    }
#endif

    FSP_PARAMETER_NOT_USED(i_p);
    FSP_PARAMETER_NOT_USED(f_p);
}

static void print_dac_status(const char * p_name, const board_dac_wave_status_t * p_st)
{
    bool     neg = false;
    uint32_t fr_i = 0U, fr_f = 0U;

    board_rtt_split_fixed(p_st->actual_freq_hz, 100U, &neg, &fr_i, &fr_f);
    board_rtt_printf("  %s: actual=%lu.%02lu Hz  lut_len=%u  gpt_period=%lu\r\n",
                     p_name,
                     (unsigned long) fr_i, (unsigned long) fr_f,
                     (unsigned int) p_st->lut_len,
                     (unsigned long) p_st->timer_period_counts);
}

void app_main(void)
{
    fsp_err_t err;
    float     actual_fs_hz = (float) BOARD_ADC_DEFAULT_FS_HZ;

    board_perf_init();
    board_rtt_init();
    board_led_init();

    board_rtt_printf("\r\n====================================================\r\n");
    board_rtt_printf("  ra6m5_dsp_0_base | ICLK=%lu MHz\r\n", (unsigned long) (SystemCoreClock / 1000000UL));
    board_rtt_printf("  ADC: 10000 pts @ 100 kHz (GPT0+ELC+DTC, P000/P001)\r\n");
    board_rtt_printf("  DAC: Dual LUT+GPT+DTC (P014/P015), FFT: 4096-pt RFFT\r\n");
    board_rtt_printf("====================================================\r\n");

    if (ARM_MATH_SUCCESS != dsp_fft_init())
    {
        board_rtt_printf("[ERR] dsp_fft_init failed!\r\n");
        while (1)
        {
            board_led_toggle(BOARD_LED0);
            R_BSP_SoftwareDelay(100U, BSP_DELAY_UNITS_MILLISECONDS);
        }
    }

    err = board_dac_wave_init();
    if (FSP_SUCCESS != err)
    {
        board_rtt_printf("[ERR] board_dac_wave_init failed: %d\r\n", (int) err);
    }

    err = board_adc_acq_init(BOARD_ADC_DEFAULT_FS_HZ, &actual_fs_hz);
    if (FSP_SUCCESS != err)
    {
        board_rtt_printf("[ERR] board_adc_acq_init failed: %d\r\n", (int) err);
    }

    /*
     * Configure dual independent DAC waveforms:
     *   DAC0 (P014): 1000 Hz Sine, 2.0 Vpp, 1.65 V offset
     *   DAC1 (P015): 2000 Hz Triangle (50% duty), 2.0 Vpp, 1.65 V offset
     *
     * Try Square or Pulse examples by swapping type & duty_pct:
     *   .type = BOARD_DAC_WAVE_SQUARE,   .duty_pct = 50.0f
     *   .type = BOARD_DAC_WAVE_PULSE,    .duty_pct = 25.0f
     */
    board_dac_wave_cfg_t dac0_cfg =
    {
        .type      = BOARD_DAC_WAVE_SINE,
        .freq_hz   = 1000.0f,
        .amp_vpp   = 2.0f,
        .offset_v  = 1.65f,
        .duty_pct  = 50.0f,
        .phase_deg = 0.0f
    };
    board_dac_wave_cfg_t dac1_cfg =
    {
        .type      = BOARD_DAC_WAVE_TRIANGLE,
        .freq_hz   = 2000.0f,
        .amp_vpp   = 2.0f,
        .offset_v  = 1.65f,
        .duty_pct  = 50.0f,
        .phase_deg = 0.0f
    };

    board_dac_wave_status_t dac0_st;
    board_dac_wave_status_t dac1_st;

    (void) board_dac_wave_config(BOARD_DAC_CH0, &dac0_cfg, &dac0_st);
    (void) board_dac_wave_config(BOARD_DAC_CH1, &dac1_cfg, &dac1_st);
    (void) board_dac_wave_sync_start();

    print_dac_status("DAC0 (P014 Sine)    ", &dac0_st);
    print_dac_status("DAC1 (P015 Triangle)", &dac1_st);
    board_rtt_printf("Loopback test: connect P014->P000 (CH0), P015->P001 (CH1)\r\n\r\n");

    uint32_t frame_id = 0U;

    while (1)
    {
        /* LED0 toggles once per measurement cycle as system heartbeat. */
        board_led_toggle(BOARD_LED0);

        uint32_t t0 = board_perf_cycles();
        err = board_adc_acq_start();
        if (FSP_SUCCESS != err)
        {
            board_rtt_printf("[ERR] board_adc_acq_start failed: %d\r\n", (int) err);
            R_BSP_SoftwareDelay(500U, BSP_DELAY_UNITS_MILLISECONDS);
            continue;
        }

        while (!board_adc_acq_is_done())
        {
            /* Wait for GPT0+ELC+DTC to complete 10,000 samples (~100 ms @ 100 kHz). */
        }
        uint32_t acq_cycles = board_perf_cycles() - t0;

        bool     neg = false;
        uint32_t acq_ms_i = 0U, acq_ms_f = 0U;
        board_rtt_split_fixed(board_perf_cycles_to_us(acq_cycles) / 1000.0f, 100U, &neg, &acq_ms_i, &acq_ms_f);
        board_rtt_printf("--- Frame #%lu | Acq 10000x2ch = %lu.%02lu ms ---\r\n",
                         (unsigned long) frame_id,
                         (unsigned long) acq_ms_i, (unsigned long) acq_ms_f);

        dsp_fft_result_t fft_res;

        uint32_t t_fft0 = board_perf_cycles();
        dsp_fft_analyze_u16(board_adc_acq_get_ch0(),
                            actual_fs_hz,
                            BOARD_ADC_VREF_V,
                            BOARD_ADC_FULL_SCALE,
                            true,
                            &fft_res);
        uint32_t fft0_cycles = board_perf_cycles() - t_fft0;
        print_ch_spectrum("CH0/P000", &fft_res, actual_fs_hz, fft0_cycles);

        uint32_t t_fft1 = board_perf_cycles();
        dsp_fft_analyze_u16(board_adc_acq_get_ch1(),
                            actual_fs_hz,
                            BOARD_ADC_VREF_V,
                            BOARD_ADC_FULL_SCALE,
                            true,
                            &fft_res);
        uint32_t fft1_cycles = board_perf_cycles() - t_fft1;
        print_ch_spectrum("CH1/P001", &fft_res, actual_fs_hz, fft1_cycles);

        board_rtt_printf("\r\n");

        /* LED1 toggles whenever a full capture + dual-channel FFT frame finishes. */
        board_led_toggle(BOARD_LED1);
        frame_id++;

        R_BSP_SoftwareDelay(900U, BSP_DELAY_UNITS_MILLISECONDS);
    }
}
