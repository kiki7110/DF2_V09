#include "stm32h7xx_hal.h"
#include "cmsis_os2.h"
#include "timer.h"

static osSemaphoreId_t sSem;

extern "C" void timer_init(void)
{
	sSem = osSemaphoreNew(1, 1, NULL);
	TIM2->CR1 = TIM_CR1_OPM;
	TIM2->DIER = TIM_DIER_UIE;
	TIM2->SR = 0;
}
	
extern "C" void timer_Expired(void)
{
	osSemaphoreRelease(sSem);
}

extern "C" void timer_Delay(uint32_t us)
{
	TIM2->CNT = 0;
	TIM2->ARR = us - 1;
	
	TIM2->CR1 = (TIM_CR1_OPM | TIM_CR1_CEN);
	
	osSemaphoreAcquire(sSem, 1);
}
