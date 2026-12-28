#include "power_monitor.h"

VoltageStatus Voltage_Check(uint32_t measured_mv,uint32_t min_mv,uint32_t max_mv)
{

		if(measured_mv>= min_mv && measured_mv <=max_mv)
		{
		  return VOLTAGE_NORMAL;
		}
		else if(measured_mv< min_mv)
		{
			return VOLTAGE_UNDER;
		}
		else
		{
			return VOLTAGE_OVER;
		}

}
