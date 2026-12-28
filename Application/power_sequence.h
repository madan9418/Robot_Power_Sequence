#ifndef POWER_SEQUENCE_H
#define POWER_SEQUENCE_H
#include "stm32f0xx.h"
typedef enum { OFF, STARTING, RUNNING, STOPPING, FAULT } PowerState;
typedef enum { NONE, START, STOP, CLEAR } PowerCommand;
extern volatile PowerState power_state;
extern volatile PowerCommand demo_command;
extern volatile uint8_t enabled_mask;
void Sequence_Fault(uint32_t now);
void Sequence_Update(uint32_t now);
#endif
