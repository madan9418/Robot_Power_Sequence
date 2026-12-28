#include "bsp_power.h"
#include "stm32f0xx_gpio.h"
#include "stm32f0xx_rcc.h"

/* PA5/6/7 are active-high LED outputs in this demo. */
#define POWER_PINS (GPIO_Pin_5 | GPIO_Pin_6 | GPIO_Pin_7)
//写死初始值是7
volatile uint8_t healthy_mask = 0;

void Power_Init(void)
{
    GPIO_InitTypeDef gpio;
    //打开GPIOA时钟 PA5 PA6 PA7设置成普通引脚
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOA, ENABLE);
	  //控制三个引脚
    Power_SetMask(0);
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = POWER_PINS;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    GPIO_Init(GPIOA, &gpio);
}
//要保证：**PA5、PA6、PA7 这三个脚，mask 规定谁亮谁就亮，剩下两个一定灭掉**。
void Power_SetMask(uint8_t mask)
{
    uint32_t pins = ((uint32_t)mask & 7u) << 5;
	  //**Bit Set/Reset Register，置位 / 复位寄存器 BSRR 是 32 位寄存器，ST 规定好划分**。
	  //- 低半段0-15置1：告诉芯片「哪几个脚拉高」
    //- 高半段16-31置1：告诉芯片「哪几个脚拉低」
	//按位或  |  把二进制数接一起  下面的被掩码强制保留的 还有把其他所有引脚的位全部清 0。
	//只有我们管控的这三个脚里要灭的那几个，被移到高半段执行关灯；其余都是 0，不起作用。
	
  	GPIOA->BSRR = pins | ((POWER_PINS & ~pins) << 16);
}


//预留的 “电源状态查询接口”，目前是模拟版本。
uint8_t Power_Healthy(void)
{
    return healthy_mask;
}
