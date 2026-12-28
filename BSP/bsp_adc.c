#include "stm32f0xx_gpio.h"
#include "stm32f0xx_rcc.h"
#include "stm32f0xx_adc.h"
#include "bsp_systick.h"
#include "stm32f0xx_dma.h"

#define  ADC_READY_TIMEOUT_MS 10u
 
 //一轮采样拿到三路电压 设置存3元素的数组
 
static volatile uint16_t adc_raw[3];



ErrorStatus BSP_ADC_Init(void)
{
	  
	  DMA_InitTypeDef dma;
	  
	  uint32_t waiting_time;
	
		GPIO_InitTypeDef gpio;
		ADC_InitTypeDef adc;
	
	
	
		GPIO_StructInit(&gpio);
	
	  RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOA,ENABLE);
	  gpio.GPIO_Mode = GPIO_Mode_AN;
	  gpio.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_4;
	  gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;
	  GPIO_Init(GPIOA,&gpio);
		
		//开ADC时钟
		RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1,ENABLE);
	
		ADC_StructInit(&adc);
		adc.ADC_ContinuousConvMode = DISABLE;
	  adc.ADC_DataAlign= ADC_DataAlign_Right;
	  adc.ADC_ExternalTrigConvEdge =ADC_ExternalTrigConvEdge_None;
	  adc.ADC_ScanDirection= ADC_ScanDirection_Upward ;
	  adc.ADC_Resolution = ADC_Resolution_12b;
	  ADC_Init(ADC1,&adc);
		ADC_ChannelConfig(ADC1, ADC_Channel_0, ADC_SampleTime_239_5Cycles);
	  ADC_ChannelConfig(ADC1, ADC_Channel_1, ADC_SampleTime_239_5Cycles);
		ADC_ChannelConfig(ADC1, ADC_Channel_4, ADC_SampleTime_239_5Cycles);
		
		//校准 使能 等就绪
		ADC_GetCalibrationFactor(ADC1);//返回校准系数
		if((ADC1->CR & ADC_CR_ADCAL) !=0u)
		{
				return ERROR;
		}
		
		ADC_Cmd(ADC1,ENABLE);
		
		waiting_time = Tick_Now();
		
		while(ADC_GetFlagStatus(ADC1,ADC_FLAG_ADRDY)!=SET)
		{
				uint32_t cur_time  = Tick_Now();
			  if((cur_time - waiting_time)>=ADC_READY_TIMEOUT_MS)
				{
						return ERROR;
				}
		}
		
		//打开DMA1时钟
		RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1,ENABLE);
		DMA_StructInit(&dma);
		//从哪里读
			dma.DMA_PeripheralBaseAddr= (uint32_t)&ADC1->DR;
		//往哪里写
			dma.DMA_MemoryBaseAddr= (uint32_t)adc_raw;
		//朝哪个方向搬
		dma.DMA_DIR = DMA_DIR_PeripheralSRC;
		
	  //每次搬多宽
		dma.DMA_MemoryDataSize= DMA_MemoryDataSize_HalfWord;
		//普通模式
		dma.DMA_Mode= DMA_Mode_Normal;
	
		//外设地址固定每次从同一个ADC1->DR读
		dma.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
		dma.DMA_PeripheralDataSize = DMA_PeripheralDataSize_HalfWord;
		//内存地址递增
		dma.DMA_MemoryInc= DMA_MemoryInc_Enable;
		//一项DMA传输默认低优先级够用
		dma.DMA_Priority= DMA_Priority_Low;
		//传输数量
		dma.DMA_BufferSize= 3;
		//关闭内存到内存模式
		dma.DMA_M2M = DMA_M2M_Disable;
		
		DMA_Init(DMA1_Channel1,&dma);
        ADC_DMARequestModeConfig(ADC1, ADC_DMAMode_Circular);
		
		return SUCCESS;
		
}

//发起三路采样
void BSP_ADC_StartScan(void)
{
	//关闭DMA1_Channel1
		DMA_Cmd(DMA1_Channel1,DISABLE);
	//清掉通道1上一轮标志
	  DMA_ClearFlag(DMA1_FLAG_GL1);
	//每轮重新准备三次搬运 搬完上一轮,计数就归零
		DMA_SetCurrDataCounter(DMA1_Channel1,3);
	
	//使能DMA通道
		DMA_Cmd(DMA1_Channel1,ENABLE);
	//打开ADC的DMA请求
		ADC_DMACmd(ADC1,ENABLE);
	//调用开始转换 ADC 按0 1 4 开始转换 按配置顺序测量通道
		ADC_StartOfConversion(ADC1);
	
}

//取走一组采样结果
uint8_t BSP_ADC_TryRead(uint16_t samples[3])
{
    
		uint8_t i;
        if(DMA_GetFlagStatus(DMA1_FLAG_TC1)==RESET)
		{
				return 0;
		}
		for(i=0;i<3u;i++)
		{
		samples[i] = adc_raw[i];
		}
    //DMA搬完标志位也要清理  DMA1通道1完成传输
		DMA_ClearFlag(DMA1_FLAG_TC1);
		return 1;

}
