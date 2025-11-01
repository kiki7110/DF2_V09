#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

typedef enum {PGA_A, PGA_B} pga_e;
typedef enum  
{
  PGA_G_HALF_QUARTER, // 0.125
  PGA_G_QUARTER,
  PGA_G_HALF,
  PGA_G_1X,
  PGA_G_2X,
  PGA_G_4X,
  PGA_G_8X,
  PGA_G_16X
} pga_gain_e;

/* Private defines -----------------------------------------------------------*/
#define EN_MUX_CHA()	A_AS_EN_GPIO_Port->BSRR = A_AS_EN_Pin
#define EN_MUX_CHB()  B_AS_EN_GPIO_Port->BSRR = B_AS_EN_Pin
#define DIS_MUX_CHA()	A_AS_EN_GPIO_Port->BSRR = (A_AS_EN_Pin << 16)
#define DIS_MUX_CHB() B_AS_EN_GPIO_Port->BSRR = (B_AS_EN_Pin << 16)

#define CHA_SELECT_IA()   A_AS_A0_GPIO_Port->BSRR = (((A_AS_A1_Pin | A_AS_A0_Pin)<<16))
#define CHA_SELECT_OFS()  A_AS_A0_GPIO_Port->BSRR = ((A_AS_A0_Pin) | (A_AS_A1_Pin<<16))
#define CHA_SELECT_OUT()  A_AS_A0_GPIO_Port->BSRR = (( A_AS_A1_Pin) | (A_AS_A0_Pin<<16))
#define CHA_SELECT_DITA() A_AS_A0_GPIO_Port->BSRR = ( A_AS_A1_Pin | A_AS_A0_Pin)

#define CHB_SELECT_IA()   B_AS_A0_GPIO_Port->BSRR = ( ((B_AS_A1_Pin | B_AS_A0_Pin)<<16))
#define CHB_SELECT_OFS()  B_AS_A0_GPIO_Port->BSRR = (( B_AS_A0_Pin) | (B_AS_A1_Pin<<16))
#define CHB_SELECT_OUT()  B_AS_A0_GPIO_Port->BSRR = (( B_AS_A1_Pin) | (B_AS_A0_Pin<<16))
#define CHB_SELECT_DITA() B_AS_A0_GPIO_Port->BSRR = ( B_AS_A1_Pin | B_AS_A0_Pin)


// digipots reset
#define SET_I2C1_GAIN_RESET() I2C1_GAIN_RESETn_GPIO_Port->BSRR = (I2C1_GAIN_RESETn_Pin<<16)
#define CLR_I2C1_GAIN_RESET() I2C1_GAIN_RESETn_GPIO_Port->BSRR = I2C1_GAIN_RESETn_Pin
#define SET_I2C1_CUR_RESET() I2C1_CUR_RESETn_GPIO_Port->BSRR = (I2C1_CUR_RESETn_Pin<<16)
#define CLR_I2C1_CUR_RESET() I2C1_CUR_RESETn_GPIO_Port->BSRR = I2C1_CUR_RESETn_Pin

#define SET_I2C2_GAIN_RESET() I2C2_GAIN_RESETn_GPIO_Port->BSRR = (I2C2_GAIN_RESETn_Pin<<16)
#define CLR_I2C2_GAIN_RESET() I2C2_GAIN_RESETn_GPIO_Port->BSRR = I2C2_GAIN_RESETn_Pin
#define SET_I2C2_CUR_RESET() I2C2_CUR_RESETn_GPIO_Port->BSRR = (I2C2_CUR_RESETn_Pin<<16)
#define CLR_I2C2_CUR_RESET() I2C2_CUR_RESETn_GPIO_Port->BSRR = I2C2_CUR_RESETn_Pin

__inline void SET_PGA_GAIN(pga_e pga, pga_gain_e gain)
{
  uint32_t shift = (pga == PGA_A)? 0 : 8;

  uint32_t val = (GPIOE->IDR & ~(0x07UL << shift)) | ((uint32_t)gain << shift);

  GPIOE->ODR = val;
}

typedef enum { BAT_LED, STATUS_LED} led_e;
typedef enum 
{
	LED_COLOR_OFF, 
	LED_COLOR_RED, 
	LED_COLOR_GREEN, 
	LED_COLOR_YELLOW, 
	LED_COLOR_ORANGE, 
	LED_COLOR_WHITE
} led_color_e;

__inline void set_led(led_e led, led_color_e color)
{
	uint32_t val = 0;
	if (led == STATUS_LED)
	{
		switch (color)
		{
			case LED_COLOR_OFF: 		val = ((FAULT_LED_Pin | WARN_LED_Pin | RDY_LED_Pin) << 16); break;
			case LED_COLOR_RED: 		val = FAULT_LED_Pin | ((WARN_LED_Pin | RDY_LED_Pin)) << 16; break;
			case LED_COLOR_GREEN: 	val = RDY_LED_Pin | ((FAULT_LED_Pin | WARN_LED_Pin)) << 16; break;
			case LED_COLOR_YELLOW: 	val = WARN_LED_Pin | ((FAULT_LED_Pin | RDY_LED_Pin)) << 16; break;
			case LED_COLOR_ORANGE:  val = RDY_LED_Pin | ((FAULT_LED_Pin | WARN_LED_Pin) << 16); break;
			case LED_COLOR_WHITE: 	val = (FAULT_LED_Pin | WARN_LED_Pin | RDY_LED_Pin); break;
		}	
		RDY_LED_GPIO_Port->BSRR = val;	
	}
	else
	{
		switch (color)
		{
			case LED_COLOR_OFF: 		val = ((BAT_LOW_LED_Pin | BAT_WARN_LED_Pin | BAT_GOOD_LED_Pin) << 16); break;
			case LED_COLOR_RED: 		val = (BAT_LOW_LED_Pin | ((BAT_WARN_LED_Pin | BAT_GOOD_LED_Pin)) << 16); break;
			case LED_COLOR_GREEN: 	val = (BAT_GOOD_LED_Pin | ((BAT_LOW_LED_Pin | BAT_WARN_LED_Pin) << 16)); break;
			case LED_COLOR_YELLOW: 	val = (BAT_WARN_LED_Pin | ((BAT_LOW_LED_Pin | BAT_GOOD_LED_Pin) << 16)); break;
			case LED_COLOR_ORANGE:  val = (BAT_GOOD_LED_Pin | ((BAT_LOW_LED_Pin | BAT_WARN_LED_Pin ) << 16)); break;
			case LED_COLOR_WHITE: 	val = (BAT_LOW_LED_Pin | BAT_WARN_LED_Pin | BAT_GOOD_LED_Pin); break;
		}	
		RDY_LED_GPIO_Port->BSRR = val;	
	}		
}

#ifdef __cplusplus
}
#endif

