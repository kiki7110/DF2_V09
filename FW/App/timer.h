#pragma once

#include "stm32h7xx_hal.h"

#ifdef __cplusplus
 extern "C" {
#endif
void timer_init(void);
void timer_Expired(void);
void timer_Delay(uint32_t us);

#ifdef __cplusplus
 }
#endif
