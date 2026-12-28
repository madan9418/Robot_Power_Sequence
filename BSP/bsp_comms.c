#include "bsp_comms.h"
//操作CAN标准库函数和结构体
#include "stm32f0xx_can.h"
//提供引脚配置和外设时钟控制
#include "stm32f0xx_gpio.h"
#include "stm32f0xx_rcc.h"

//提供串口的标准库函数及结构体
#include "stm32f0xx_usart.h"


//CAN通信使用 约定CAN命令帧编号 比如控制器发0x300,数据放‘s’ 表示请求启动
#define COMMAND_ID 0x300u
//约定CAN 状态帧编号 控制器用它传回三路电源的状态
#define STATUS_ID  0x301u
//CAN的目标速率 每秒125000位 后面用它算时钟分频  目标速率决定一个位要用多久1/125000=8*10-6   
#define CAN_RATE   125000u


//软件标记 开机初始值0 CAN初始化和过滤器都配置好以后设置位1
static uint8_t can_ready;

//串口状态上报用
static char report[] = "state=0 mask=0 feedback=0\r\n"; //串口上报用的文本 三个0预留给状态输出 反馈的位置
static unsigned int tx_index = sizeof(report) - 1u; //记录下一个待发字符的位置 包含末尾字符结束符

//开机时 把串口和CAN准备好

void Comms_Init(void)
{
	  //先声明结构体 再打开时钟
	  //存放引脚设置
    GPIO_InitTypeDef pins;
	  //串口设置
    USART_InitTypeDef serial;
	  //接收当前时钟频率
    RCC_ClocksTypeDef clocks;
	  //CAN设置
    CAN_InitTypeDef can;
	  //CAN收帧筛选条件（滤波器）
    CAN_FilterInitTypeDef filter;
	
	  //timing_base 用于下面的CAN分频计算  规定了一位用16个时间单位
	//为了达到目标速率 CAN每秒需要走多少个时间单位 数值的单位是时间单位/秒
    uint32_t timing_base = CAN_RATE * 16u;
    //使能GPIOA USART2 CAN时钟
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2 | RCC_APB1Periph_CAN, ENABLE);

    GPIO_StructInit(&pins);
	//配置成复用模式
    pins.GPIO_Mode = GPIO_Mode_AF;
    //内部上拉
		pins.GPIO_PuPd = GPIO_PuPd_UP;
    //PA2 PA3选中
		pins.GPIO_Pin = GPIO_Pin_2 | GPIO_Pin_3;
    //给PA2 PA3复用功能1 对应USART2的发送和接收
		GPIO_PinAFConfig(GPIOA, GPIO_PinSource2, GPIO_AF_1);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource3, GPIO_AF_1);
		//初始化
    GPIO_Init(GPIOA, &pins);

    //串口默认参数包括8位数据 无校验 1位停止位
    USART_StructInit(&serial);
		//设置波特率115200
    serial.USART_BaudRate = 115200u;
		//串口参数写进USART2
    USART_Init(USART2, &serial);
		//使能USART2 接收发命令
    USART_Cmd(USART2, ENABLE);
    //同样用于CAN的GPIO引脚复用配置
    pins.GPIO_Pin = GPIO_Pin_11 | GPIO_Pin_12;
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource11, GPIO_AF_4);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource12, GPIO_AF_4);
    GPIO_Init(GPIOA, &pins);

		//用外设时钟算CAN速率 
		//取得当前时钟配置 
    RCC_GetClocksFreq(&clocks);
    if (clocks.PCLK_Frequency < timing_base ||
        clocks.PCLK_Frequency % timing_base != 0u)
        return;
    //8 微秒里，外设时钟走了多少次  48MHZ 外设时钟周期/秒 即每秒走48000000次 每微秒走48次

	
		//配置CAN结构体 先填默认参数
    CAN_StructInit(&can);
		//配置正常总线通信模式
    can.CAN_Mode = CAN_Mode_Normal;
		//允许CAN控制器在进入总线关闭状态后按硬件规则自动恢复
    can.CAN_ABOM = ENABLE;
		//关闭自动重发 。这份代码会定期上报最新状态 ，一次发送失败后后续还有新的状态帧发送机会。
    can.CAN_NART = ENABLE;
    //填入计算的位时序
		//第一段13个
		can.CAN_BS1 = CAN_BS1_13tq;
		//第二段2个
    can.CAN_BS2 = CAN_BS2_2tq;
    can.CAN_Prescaler = (uint16_t)(clocks.PCLK_Frequency / timing_base);
    if (CAN_Init(CAN, &can) != CAN_InitStatus_Success)
        return;
		
    //在我们项目里，一个位总长是 8 微秒，接收端大约在这个位开始后 7 微秒读电平。
		//13 和 2 是这份代码选用的一组配置，实际总线是否合适还要结合线缆、收发器和各节点的时钟误差。
		//同步段的 1 是 CAN 规定的，第一段的 13 和第二段的 2 是我们在手册允许的范围内选的。
		
		
		//过滤器只接收我们约定的命令帧
    // 这段的作用是让 CAN 硬件先筛一遍，只把编号 0x300 的标准数据帧放进接收队列。
		//	使用第 0 组过滤器。
    filter.CAN_FilterNumber = 0;
		//用掩码指定哪些位必须匹配。掩码某一位为 1，就检查那一位。 掩码模式
    filter.CAN_FilterMode = CAN_FilterMode_IdMask;
		//设置滤波器32位宽度
    filter.CAN_FilterScale = CAN_FilterScale_32bit;
		
		
    //标准帧（CAN 2.0A / CBFF）使用 11 位标识符**，
		//由 CAN 协议规范（ISO 11898 系列、CAN 2.0）规定
		
		
		//- 标准帧 ID 是 11 位，在 32 位滤波器寄存器里**左对齐**。
    //`COMMAND_ID << 5` 是把标准 ID 放到寄存器高位位置；
		//低 16 位 `FilterIdLow = 0`。
    filter.CAN_FilterIdHigh = COMMAND_ID << 5;
    filter.CAN_FilterIdLow = 0;
		//
    filter.CAN_FilterMaskIdHigh = 0xffe0u;
    
		//**标识符扩展位（IDE 位）作用：判断这帧是**标准帧**还是**扩展帧**
		// IDE 0标准帧 IDE 1扩展帧
		//RTR远程发送请求位 判断这帧是**值0  数据帧**还是**值1 远程请求帧**
		
		/*- `bit2 = 1`：IDE 位要检查；
      - `bit1 = 1`：RTR 位要检查；
      - `bit0 = 0`：保留位不检查。
			filter.CAN_FilterIdLow = 0发现被赋值为0检查后则确定只允许标准数据帧通过
			*/
		filter.CAN_FilterMaskIdLow = 6u; /* Match standard data frames. */
		
		
		//匹配成功的报文，放进 **FIFO0**。
    filter.CAN_FilterFIFOAssignment = CAN_Filter_FIFO0;
    filter.CAN_FilterActivation = ENABLE;
    CAN_FilterInit(&filter);
    can_ready = 1;
}

		//8*48=384次外设时钟
		//把这 384 次分给 CAN 的 16 个时间单位 分别是同步段1个 第一段13个 第二段2个
		//384/16 = 24次  这个就是预分频值


//串口读一个字节
uint8_t Console_Read(void)
{
	  //**检查 ORE（Overrun Error，溢出错误）**
    if (USART_GetFlagStatus(USART2, USART_FLAG_ORE) != RESET)
			//清掉ORE 避免错误标志一直卡住接收
        USART_ClearFlag(USART2, USART_FLAG_ORE);
		//检查RXNE 接收寄存器非空 RXNE=1 有数据可读 RXNE 还没收到数据返回0
    if (USART_GetFlagStatus(USART2, USART_FLAG_RXNE) == RESET)
        return 0;
		//有数据用USART_ReceiveData()取出来
    return (uint8_t)USART_ReceiveData(USART2);
} 

//填好一条状态消息
void Console_Report(uint8_t state, uint8_t mask, uint8_t feedback)
{   //tx_index 记的是下一个要交给串口的字符下标
	//判断上一条有没有送完（有没有到末尾）
    if (tx_index != sizeof(report) - 1u)
        return;
    //之前全局定义好report 字符数组了 往里改数字部分即可 找到对应索引 
    report[6] = '0' + state;
    report[13] = '0' + mask;
    report[24] = '0' + feedback;
    tx_index = 0;
}

//每轮推进一个字符
void Console_Update(void)
{
	 //判断没有传到最后并且串口标志 发送数据寄存器可以接收字符
    if (tx_index < sizeof(report) - 1u &&
        USART_GetFlagStatus(USART2, USART_FLAG_TXE) != RESET)
		    //条件满足 把report[tx_index]交给串口 
        USART_SendData(USART2, (uint8_t)report[tx_index++]);
}

//从接收队列取一帧 
uint8_t Can_Read(void)
{
	  //准备一个结构体来接收一帧 
    CanRxMsg frame;
	  //看CAN配置好没 队列里有没有帧
    if (!can_ready || !CAN_MessagePending(CAN, CAN_FIFO0))
        return 0;
		//有帧 用CAN_Receive取出来
    CAN_Receive(CAN, CAN_FIFO0, &frame);
		//检查标准帧 数据帧 编号 长度
    if (frame.IDE != CAN_Id_Standard || frame.RTR != CAN_RTR_Data ||
        frame.StdId != COMMAND_ID || frame.DLC != 1u)
        return 0;
		//检查通过可以交给主程序
    return frame.Data[0];
}


//三项状态封装成一帧
void Can_Report(uint8_t state, uint8_t mask, uint8_t feedback)
{
    CanTxMsg frame = {0};
    if (!can_ready)
        return;
    frame.StdId = STATUS_ID;
    frame.IDE = CAN_Id_Standard;
    frame.RTR = CAN_RTR_Data;
		//有效数据有三个字节
    frame.DLC = 3;
    frame.Data[0] = state;
    frame.Data[1] = mask;
    frame.Data[2] = feedback;
    CAN_Transmit(CAN, &frame);
}
