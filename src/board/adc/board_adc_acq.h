#ifndef BOARD_ADC_ACQ_H_
#define BOARD_ADC_ACQ_H_

#include <stdbool.h>
#include <stdint.h>
#include "hal_data.h"

/** Number of samples captured per channel in each frame. */
#define BOARD_ADC_SAMPLE_COUNT      (10000U)

/** Default periodic sampling rate in Hz (triggered by GPT0 via ELC). */
#define BOARD_ADC_DEFAULT_FS_HZ     (100000U)

/** ADC electrical scaling constants (12-bit right-aligned, VREFH = 3.3V). */
#define BOARD_ADC_VREF_V            (3.3f)
#define BOARD_ADC_FULL_SCALE        (4095.0f)

/**
 * Initialize ELC, GPT0, ADC0/1, and DTC transfer engines for dual-channel
 * synchronous periodic sampling (CH0 = AN000/P000, CH1 = AN101/P001).
 */
fsp_err_t board_adc_acq_init(uint32_t sample_rate_hz, float * p_actual_fs_hz);

/** Start a single 10,000-sample dual-channel capture via GPT0 + ELC + DTC. */
fsp_err_t board_adc_acq_start(void);

/** Return true once both ADC0 and ADC1 have completed BOARD_ADC_SAMPLE_COUNT samples. */
bool board_adc_acq_is_done(void);

/** Access raw 12-bit sample buffers (valid after board_adc_acq_is_done() returns true). */
const uint16_t * board_adc_acq_get_ch0(void);
const uint16_t * board_adc_acq_get_ch1(void);

/** Return the actual realized GPT0 sampling frequency in Hz. */
float board_adc_acq_get_fs_hz(void);

#endif /* BOARD_ADC_ACQ_H_ */
