#ifndef BSP_ADC_H
#define BSP_ADC_H

#include "stm32f0xx.h"
ErrorStatus BSP_ADC_Init(void);
void BSP_ADC_StartScan(void);
uint8_t BSP_ADC_TryRead(uint16_t samples[3]);

#endif
