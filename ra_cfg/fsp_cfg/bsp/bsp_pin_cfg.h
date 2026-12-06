/* generated configuration header file - do not edit */
#ifndef BSP_PIN_CFG_H_
#define BSP_PIN_CFG_H_
#include "r_ioport.h"

/* Common macro for FSP header files. There is also a corresponding FSP_FOOTER macro at the end of this file. */
FSP_HEADER

#define ADC0_CH0 (BSP_IO_PORT_00_PIN_00)
#define ADC1_CH1 (BSP_IO_PORT_00_PIN_01)
#define DAC0_OUT (BSP_IO_PORT_00_PIN_14)
#define DAC1_OUT (BSP_IO_PORT_00_PIN_15)
#define LED0 (BSP_IO_PORT_04_PIN_01)
#define LED1 (BSP_IO_PORT_04_PIN_02)

extern const ioport_cfg_t g_bsp_pin_cfg; /* R7FA6M5BH3CFB.pincfg */

void BSP_PinConfigSecurityInit();

/* Common macro for FSP header files. There is also a corresponding FSP_HEADER macro at the top of this file. */
FSP_FOOTER
#endif /* BSP_PIN_CFG_H_ */
