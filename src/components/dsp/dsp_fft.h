#ifndef DSP_FFT_H_
#define DSP_FFT_H_

#include <stdbool.h>
#include <stdint.h>
#include "arm_math.h"

/** Fixed 4096-point real FFT configuration. */
#define DSP_FFT_LEN     (4096U)
#define DSP_FFT_BINS    (DSP_FFT_LEN / 2U)

typedef struct
{
    uint16_t bin;
    float    freq_hz;
    float    mag_v;         ///< Single-sided peak amplitude in Volts
    float    phase_deg;     ///< Phase angle in degrees [-180, +180]
} dsp_fft_peak_t;

typedef struct
{
    float          dc_v;        ///< Time-domain DC mean voltage
    float          rms_v;       ///< Time-domain AC RMS voltage (DC removed)
    float          vpp_v;       ///< Time-domain peak-to-peak voltage
    dsp_fft_peak_t peak;        ///< Dominant AC spectral peak (bin >= 1)
    const float  * p_mag_v;     ///< Pointer to 2048-bin magnitude spectrum (Volts peak)
    const float  * p_phase_deg; ///< Pointer to 2048-bin phase spectrum (degrees)
    uint16_t       num_bins;    ///< Number of valid single-sided bins (2048)
} dsp_fft_result_t;

/** Initialize CMSIS-DSP 4096-point RFFT instance and precompute Hanning window. */
arm_status dsp_fft_init(void);

/**
 * Analyze the first 4096 raw 12-bit ADC samples:
 * converts to Volts, removes DC, applies optional Hanning window, executes 4096-pt RFFT,
 * and populates single-sided magnitude (V peak) and phase (deg) spectra.
 */
void dsp_fft_analyze_u16(const uint16_t   * p_raw,
                         float              fs_hz,
                         float              vref_v,
                         float              full_scale,
                         bool               use_hanning,
                         dsp_fft_result_t * p_out);

/**
 * Extract top-K local spectral peaks sorted descending by magnitude.
 * Returns number of peaks written to p_peaks.
 */
uint16_t dsp_fft_find_top_peaks(const dsp_fft_result_t * p_res,
                                float                    fs_hz,
                                dsp_fft_peak_t         * p_peaks,
                                uint16_t                 max_peaks);

#endif /* DSP_FFT_H_ */
