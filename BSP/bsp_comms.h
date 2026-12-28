#ifndef BSP_COMMS_H
#define BSP_COMMS_H
#include "stm32f0xx.h"
void Comms_Init(void);
uint8_t Console_Read(void);
void Console_Report(uint8_t state, uint8_t mask, uint8_t feedback);
void Console_Update(void);
uint8_t Can_Read(void);
void Can_Report(uint8_t state, uint8_t mask, uint8_t feedback);
#endif
