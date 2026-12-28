#include "bsp_systick.h"
static volatile uint32_t milliseconds;
uint32_t Tick_Init(void)
{
	  //更新全局SystemCoreClock 得到当前内核频率
    SystemCoreClockUpdate();
	//配置 SysTick定时器 计数到0时触发中断
	//SystemCoreClock/1000每计满这么多时钟周期刚好是1ms
    return SysTick_Config(SystemCoreClock / 1000u);
}
//找startup_板子编号.s文件得到外部中断函数名字
void SysTick_Handler(void)
{
    ++milliseconds;
}

//自己起的名
uint32_t Tick_Now(void)
{
    return milliseconds;
}
