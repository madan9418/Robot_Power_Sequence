#include "power_monitor.h"
#include "bsp_comms.h"
#include "bsp_power.h"
#include "bsp_systick.h"
#include "power_sequence.h"
#include "bsp_adc.h"

static PowerCommand Decode(uint8_t byte)
{
    switch (byte)
    {
        case 's': return START;
        case 'x': return STOP;
        case 'c': return CLEAR;
        default: return NONE;
    }
}

/* Example hardware profile: 3.3 V ADC reference, 2:1 dividers, three 5 V rails. */
#define ADC_REF_MV       3300u
#define DIVIDER_GAIN     2u
#define RAIL_MIN_MV      4750u
#define RAIL_MAX_MV      5250u
#define SCAN_PERIOD_MS   10u
#define SCAN_TIMEOUT_MS  10u

static uint8_t UpdateFeedback(const uint16_t samples[3])
{
    uint8_t i;
    uint8_t normal = 0;
    uint8_t over = 0;
    for (i = 0; i < 3; ++i)
    {
        uint32_t mv = ((uint32_t)samples[i] * ADC_REF_MV * DIVIDER_GAIN + 2047u) / 4095u;
        VoltageStatus status = Voltage_Check(mv, RAIL_MIN_MV, RAIL_MAX_MV);
			  //左移 << 是选中第几路，按位或 | 是把这一路记进去，同时保留前面已经记下的路。
        if (status == VOLTAGE_NORMAL)
            normal |= (1u << i);
        if (status == VOLTAGE_OVER)
            over |= (1u << i);
    }
    healthy_mask = normal;
    return over;
}

int main(void)
{
	  //	放三路 ADC 的原始读数
    uint16_t samples[3];
	  //	记住有没有一轮采样正在等结果。刚开机是 0；发起采样后设为 1，或者等到超时，就清回 0
    uint8_t scan_pending = 0;
	  //	记住手里有没有一整组可以用的采样结果。
    uint8_t sample_valid = 0;
	  //最近一组结果里，哪几路过压。
    uint8_t over_mask = 0;
    //ADC 采样功能当前是否可用
	  ErrorStatus adc_status;
	  //最近一轮采样是第几毫秒开始的
    uint32_t scan_started_at = 0;
    //上次上报状态是第几毫秒。
	  uint32_t last_report = 0;
    //关闭三路输出
    Power_Init();
	  //启动毫秒计时
    if (Tick_Init() != 0u)
    {
        Sequence_Fault(0);
        for (;;) { __NOP(); }
    }
		//初始化ADC
    adc_status = BSP_ADC_Init();
    Comms_Init();
    if (adc_status == SUCCESS)
    {
        scan_started_at = Tick_Now();
			  //开始采样
        BSP_ADC_StartScan();
        scan_pending = 1;
    }
    else
        Sequence_Fault(Tick_Now());

    for (;;)
    {   //等命令消息 记录当前时间
        uint32_t now = Tick_Now();
			  //读来自串口的命令
        PowerCommand command = Decode(Console_Read());
			  //读来自另一个板子的CAN消息
        PowerCommand can_command = Decode(Can_Read());
        //消息中有停止或者没消息 就把命令设为停止
        if (can_command == STOP || command == NONE)
            command = can_command;
        //如果开始采样
        if (scan_pending)
        {   //判断现在到开始时间是否超时
            if (now - scan_started_at >= SCAN_TIMEOUT_MS)
							{   //超时了 adc状态变成ERROR其他变量全部初始化为0
                adc_status = ERROR;
                scan_pending = 0;
                sample_valid = 0;
                healthy_mask = 0;
								//当前获取命令状态 掩码啥的全部恢复初始化
                Sequence_Fault(now);
            }
						//没超时且有读数的情况
            else if (BSP_ADC_TryRead(samples))
            {   //判断三路电压，记下哪些路过压
                over_mask = UpdateFeedback(samples);
							  // 记下：手里有一组可以用的结果
                sample_valid = 1;
							  //记下：这轮已经取完，不用再等
                scan_pending = 0;
            }
        }
        if (adc_status == SUCCESS && !scan_pending && now - scan_started_at >= SCAN_PERIOD_MS)
        {
            scan_started_at = now;
            BSP_ADC_StartScan();
            scan_pending = 1;
        }

        if (sample_valid)
        {
            if (over_mask & enabled_mask)
                Sequence_Fault(now);
            else
            {
                if (command != NONE && demo_command != STOP)
                    demo_command = command;
                Sequence_Update(now);
            }
        }

        if (now - last_report >= 100u)
        {
            last_report = now;
            Console_Report(power_state, enabled_mask, healthy_mask);
            Can_Report(power_state, enabled_mask, healthy_mask);
        }
        Console_Update();
    }
}
