#include "power_sequence.h"
#include "bsp_power.h"

#define STEP_MS 500u //至少等 500 毫秒，再判断能不能开下一路。
#define START_TIMEOUT_MS 2000u //这一路最晚要在 2 秒内通过检查。

//电源上电时序状态机
volatile PowerState power_state = OFF; // 当前状态：OFF / STARTING / RUNNING / STOPPING / FAULT
volatile PowerCommand demo_command = NONE;// 收到的命令：START / STOP / CLEAR / NONE
volatile uint8_t enabled_mask;// 当前已经打开哪几路电源
static uint32_t changed_at;// 状态变更那一刻的时间戳
//辅助函数 
static void Apply(uint8_t mask, uint32_t now)
{
	  //输出引脚设置成mask
    Power_SetMask(mask);
	  //记住现在打开的是哪几路
    enabled_mask = mask;
	  //记录这次变更的时间
    changed_at = now;
}

void Sequence_Fault(uint32_t now)
{
    Apply(0, now);
    demo_command = NONE;
    power_state = FAULT;
}

void Sequence_Update(uint32_t now)
{
	  //临时拿命令值 掩码值
    PowerCommand command = demo_command;
    uint8_t mask = enabled_mask;
	  //模拟的电源健康反馈
    uint8_t healthy = Power_Healthy();
    uint32_t elapsed = now - changed_at;
    uint8_t required = (power_state == STARTING) ? (mask >> 1) : mask;

    if (command != NONE)
        demo_command = NONE;

    /* During startup, previously accepted rails must remain healthy. */
    if ((healthy & required) != required)
    {
        Apply(0, now);
        power_state = FAULT;
        return;
    }
    //获取当前状态
    switch (power_state)
    {
			  // OFF状态
        case OFF:
					  //如果命令是开启
            if (command == START)
            {   //掩码传1打开现在第一路，now把当前时间返回了
                Apply(1, now);
							//状态就变更为STARTING
                power_state = STARTING;
            }
						//跳出开关语句
            break;
				// STARTING状态 没有特殊处理 到下一个运行状态
        case STARTING:
				//运行状态
        case RUNNING:
					  //如果命令是停止stop
            if (command == STOP)
            {   //逆序关闭3 2 1 高位0移动到它的右边一位则（高位优先）关闭 
                Apply(mask >> 1, now);
							  //状态变为停止
                power_state = STOPPING;
            }
						//不是停止则判断当前运行是否是开始状态
            else if (power_state == STARTING)
            {   //等待时间大于超时阈值时间
                if (elapsed >= START_TIMEOUT_MS)
                {
									  //全部关闭
                    Apply(0, now);
									  //状态变成FAULT故障锁定
                    power_state = FAULT;
                }
								//已经过了最低要求等待的时间500ms 并且已经打开的电源状态都正常
                else if (elapsed >= STEP_MS && (healthy & mask) == mask)
                {
									  //如果都正常开启 状态保持RUNNING
                    if (mask == 7u)
                        power_state = RUNNING;
										//否则 应该继续开始下一路
                    else
                        Apply((mask << 1) | 1u, now);
                }
            }
						//退出
            break;
					
        case STOPPING:
            if (elapsed >= STEP_MS)
            {
							  //  停止状态要逆序关闭一路
                Apply(mask >> 1, now);
							//如果全关闭了掩码为0 则状态变为OFF
                if (enabled_mask == 0u)
                    power_state = OFF;
            }
						//退出
            break;
				//如果是故障状态
        case FAULT:
					  //如果命令收到CLEAR 清除故障锁定
            if (command == CLEAR)
							  //变为全部关闭状态
                power_state = OFF;
            break;
    }
}

