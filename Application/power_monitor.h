#ifndef POWER_MONITOR_H
#define POWER_MONITOR_H
#include <stdint.h>

typedef enum {

	 VOLTAGE_NORMAL,
    VOLTAGE_UNDER,
    VOLTAGE_OVER

}VoltageStatus;
VoltageStatus Voltage_Check(uint32_t measured_mv,uint32_t min_mv,uint32_t max_mv);
#endif
