#include "components/dsp/dsp_fft.h"
#include <math.h>

#ifndef DSP_FFT_PI_F
 #define DSP_FFT_PI_F           (3.14159265358979f)
#endif

#define DSP_FFT_PHASE_MIN_V     (0.002f)

static arm_rfft_fast_instance_f32 s_rfft_inst;
static float32_t s_hanning_win[DSP_FFT_LEN];
static float32_t s_fft_in[DSP_FFT_LEN];
static float32_t s_fft_out[DSP_FFT_LEN];
static float32_t s_mag_v[DSP_FFT_BINS];
static float32_t s_phase_deg[DSP_FFT_BINS];

arm_status dsp_fft_init(void)
{
    for (uint32_t n = 0U; n < DSP_FFT_LEN; n++)
    {
        /* Periodic Hanning window (coherent gain = 0.5). */
        s_hanning_win[n] = 0.5f * (1.0f - cosf((2.0f * DSP_FFT_PI_F * (float) n) / (float) DSP_FFT_LEN));
    }

    return arm_rfft_fast_init_f32(&s_rfft_inst, (uint16_t) DSP_FFT_LEN);
}

void dsp_fft_analyze_u16(const uint16_t   * p_raw,
                         float              fs_hz,
                         float              vref_v,
                         float              full_scale,
                         bool               use_hanning,
                         dsp_fft_result_t * p_out)
{
    if ((NULL == p_raw) || (NULL == p_out) || (full_scale <= 0.0f) || (fs_hz <= 0.0f))
    {
        return;
    }

    const float scale = vref_v / full_scale;
    float vmin = vref_v;
    float vmax = 0.0f;

    for (uint32_t i = 0U; i < DSP_FFT_LEN; i++)
    {
        float v = (float) p_raw[i] * scale;
        s_fft_in[i] = v;
        if (v < vmin)
        {
            vmin = v;
        }
        if (v > vmax)
        {
            vmax = v;
        }
    }

    float32_t dc_mean = 0.0f;
    arm_mean_f32(s_fft_in, DSP_FFT_LEN, &dc_mean);

    /* Remove DC offset before computing AC RMS and windowing. */
    arm_offset_f32(s_fft_in, -dc_mean, s_fft_in, DSP_FFT_LEN);

    float32_t ac_rms = 0.0f;
    arm_rms_f32(s_fft_in, DSP_FFT_LEN, &ac_rms);

    if (use_hanning)
    {
        arm_mult_f32(s_fft_in, s_hanning_win, s_fft_in, DSP_FFT_LEN);
    }

    /* Forward 4096-point real FFT (input buffer is modified in-place by CMSIS-DSP). */
    arm_rfft_fast_f32(&s_rfft_inst, s_fft_in, s_fft_out, 0U);

    /* Coherent gain compensation: Rect = 2/N, Hanning = 4/N (single-sided peak Volts). */
    const float amp_scale = use_hanning ? (4.0f / (float) DSP_FFT_LEN) : (2.0f / (float) DSP_FFT_LEN);
    const float rad2deg   = 180.0f / DSP_FFT_PI_F;

    /* Bin 0 holds DC residual after offset removal. */
    s_mag_v[0]     = fabsf(s_fft_out[0]) * (amp_scale * 0.5f);
    s_phase_deg[0] = 0.0f;

    uint16_t best_bin = 1U;
    float    best_mag = -1.0f;

    for (uint16_t k = 1U; k < DSP_FFT_BINS; k++)
    {
        float re  = s_fft_out[2U * (uint32_t) k];
        float im  = s_fft_out[2U * (uint32_t) k + 1U];
        float mag = sqrtf(re * re + im * im) * amp_scale;

        s_mag_v[k] = mag;
        s_phase_deg[k] = (mag >= DSP_FFT_PHASE_MIN_V) ? (atan2f(im, re) * rad2deg) : 0.0f;

        if (mag > best_mag)
        {
            best_mag = mag;
            best_bin = k;
        }
    }

    p_out->dc_v           = dc_mean;
    p_out->rms_v          = ac_rms;
    p_out->vpp_v          = vmax - vmin;
    p_out->peak.bin       = best_bin;
    p_out->peak.freq_hz   = ((float) best_bin * fs_hz) / (float) DSP_FFT_LEN;
    p_out->peak.mag_v     = s_mag_v[best_bin];
    p_out->peak.phase_deg = s_phase_deg[best_bin];
    p_out->p_mag_v        = s_mag_v;
    p_out->p_phase_deg    = s_phase_deg;
    p_out->num_bins       = (uint16_t) DSP_FFT_BINS;
}

uint16_t dsp_fft_find_top_peaks(const dsp_fft_result_t * p_res,
                                float                    fs_hz,
                                dsp_fft_peak_t         * p_peaks,
                                uint16_t                 max_peaks)
{
    if ((NULL == p_res) || (NULL == p_peaks) || (0U == max_peaks) || (p_res->num_bins < 3U))
    {
        return 0U;
    }

    uint16_t count = 0U;

    for (uint16_t k = 1U; k < (uint16_t) (p_res->num_bins - 1U); k++)
    {
        float m = p_res->p_mag_v[k];
        if ((m >= p_res->p_mag_v[k - 1U]) && (m >= p_res->p_mag_v[k + 1U]) && (m >= DSP_FFT_PHASE_MIN_V))
        {
            /* Insertion sort into top-K array descending by magnitude. */
            uint16_t insert_at = count;
            if (count < max_peaks)
            {
                count++;
            }
            else if (m <= p_peaks[max_peaks - 1U].mag_v)
            {
                continue;
            }
            else
            {
                insert_at = max_peaks - 1U;
            }

            while ((insert_at > 0U) && (m > p_peaks[insert_at - 1U].mag_v))
            {
                if (insert_at < max_peaks)
                {
                    p_peaks[insert_at] = p_peaks[insert_at - 1U];
                }
                insert_at--;
            }

            p_peaks[insert_at].bin       = k;
            p_peaks[insert_at].freq_hz   = ((float) k * fs_hz) / (float) DSP_FFT_LEN;
            p_peaks[insert_at].mag_v     = m;
            p_peaks[insert_at].phase_deg = p_res->p_phase_deg[k];
        }
    }

    return count;
}
