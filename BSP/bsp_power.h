#ifndef BSP_POWER_H
#define BSP_POWER_H
#include "stm32f0xx.h"
void Power_Init(void);
void Power_SetMask(uint8_t mask);
uint8_t Power_Healthy(void);
extern volatile uint8_t healthy_mask;
#endif
