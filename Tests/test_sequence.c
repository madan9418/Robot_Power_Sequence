#include "power_sequence.h"
#include "bsp_power.h"

static uint8_t feedback;
static uint8_t gpio_mask;
volatile unsigned int tests_passed;
volatile unsigned int failed_step;
volatile unsigned int test_done;

void SystemInit(void) {}
void Power_SetMask(uint8_t mask) { gpio_mask = mask; }
uint8_t Power_Healthy(void) { return feedback; }

static void Check(unsigned int step, PowerState state, uint8_t mask)
{
    if (power_state != state || enabled_mask != mask || gpio_mask != mask)
    {
        failed_step = step;
        for (;;) {}
    }
    ++tests_passed;
}

int main(void)
{
    feedback = 7;
    demo_command = START;
    Sequence_Update(0);    Check(1, STARTING, 1);
    Sequence_Update(499);  Check(2, STARTING, 1);
    Sequence_Update(500);  Check(3, STARTING, 3);
    Sequence_Update(1000); Check(4, STARTING, 7);
    Sequence_Update(1500); Check(5, RUNNING, 7);

    feedback = 3;
    Sequence_Update(1501); Check(6, FAULT, 0);
    feedback = 7;
    demo_command = START;
    Sequence_Update(1502); Check(7, FAULT, 0);
    demo_command = CLEAR;
    Sequence_Update(1503); Check(8, OFF, 0);

    feedback = 0;
    demo_command = START;
    Sequence_Update(2000); Check(9, STARTING, 1);
    Sequence_Update(3999); Check(10, STARTING, 1);
    Sequence_Update(4000); Check(11, FAULT, 0);
    test_done = 1;
    for (;;) {}
}
