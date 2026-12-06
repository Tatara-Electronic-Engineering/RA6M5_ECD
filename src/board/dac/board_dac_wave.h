#ifndef BOARD_DAC_WAVE_H_
#define BOARD_DAC_WAVE_H_

#include <stdint.h>
#include "hal_data.h"

/** Maximum LUT length per period (matches RA6M5 DTC Repeat mode 256-entry limit). */
#define BOARD_DAC_LUT_MAX_LEN       (256U)

/** Safe maximum DAC update rate (Hz) to respect 12-bit DAC settling time (~3-4 us). */
#define BOARD_DAC_MAX_UPDATE_HZ     (600000.0f)

/** DAC full-scale reference voltage. */
#define BOARD_DAC_VREF_V            (3.3f)

typedef enum
{
    BOARD_DAC_CH0 = 0,
    BOARD_DAC_CH1 = 1
} board_dac_ch_t;

typedef enum
{
    BOARD_DAC_WAVE_SINE = 0,        ///< Sine wave
    BOARD_DAC_WAVE_SQUARE,          ///< Fixed 50% duty square wave
    BOARD_DAC_WAVE_TRIANGLE,        ///< Triangle / asymmetric ramp wave (duty 0..100%)
    BOARD_DAC_WAVE_PULSE            ///< Variable-duty pulse wave (duty 0..100%)
} board_dac_wave_type_t;

typedef struct
{
    board_dac_wave_type_t type;
    float freq_hz;                  ///< Output frequency in Hz (0..100000; <=0 outputs DC offset)
    float amp_vpp;                  ///< Peak-to-peak amplitude in Volts (0..3.3V)
    float offset_v;                 ///< DC center offset in Volts (0..3.3V)
    float duty_pct;                 ///< Duty cycle in % (0..100; used by TRIANGLE & PULSE)
    float phase_deg;                ///< Initial phase offset in degrees (for dual-CH phase diff)
} board_dac_wave_cfg_t;

typedef struct
{
    float    actual_freq_hz;        ///< Realized frequency after integer GPT period rounding
    uint16_t lut_len;               ///< Active LUT points per waveform period (4..256)
    uint32_t timer_period_counts;   ///< GPT period in PCLKD raw counts
} board_dac_wave_status_t;

/** Initialize DAC0/1, GPT1/2, and DTC Repeat transfer engines. */
fsp_err_t board_dac_wave_init(void);

/** Configure and start waveform output on the specified DAC channel. */
fsp_err_t board_dac_wave_config(board_dac_ch_t              ch,
                                const board_dac_wave_cfg_t * p_cfg,
                                board_dac_wave_status_t    * p_status);

/** Stop waveform generation on the specified DAC channel. */
fsp_err_t board_dac_wave_stop(board_dac_ch_t ch);

/** Synchronously reset and start both DAC channels together (preserves phase_deg delta). */
fsp_err_t board_dac_wave_sync_start(void);

#endif /* BOARD_DAC_WAVE_H_ */
