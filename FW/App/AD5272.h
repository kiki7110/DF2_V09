#pragma once

#include "stm32h7xx_hal.h"

#define AD5272_I2C_ADDR			(0x2f << 1)

// Command code
#define AD5272_RDAC_WRITE 	 (uint8_t)(0x01<<2)
#define AD5272_RDAC_READ  	 (uint8_t)(0x02<<2)    // read the RDAC wiper register, data NC
#define AD5272_50TP_WRITE 	 (uint8_t)(0x03<<2)    // Store RDAC setting to 50-TP, data NC
#define AD5272_5SOFT_RESET 	 (uint8_t)(0x04<<2)    //  data NC
#define AD5272_CONTROL_WRITE (uint8_t)(0x07<<2)

// Control register bits ==>
#define AD5272_50TP_WRITE_ENABLE 0x01
#define AD5272_RDAC_WIPER_WRITE_ENABLE 0x02
#define AD5272_RDAC_CALIB_DISABLE 0x04
#define AD5272_50TP_WRITE_SUCCESS 0x08

class AD5272
{
public:
	AD5272(): _hi2c(nullptr), _addr(AD5272_I2C_ADDR){}
		
  explicit AD5272(I2C_HandleTypeDef *, uint16_t, GPIO_TypeDef *, uint16_t);

  HAL_StatusTypeDef enable_write();
  HAL_StatusTypeDef write(uint16_t data);  // RDAC
  HAL_StatusTypeDef read();  // RDAC
  void reset();
private:
  I2C_HandleTypeDef *_hi2c;
  GPIO_TypeDef *_resetPort;
  uint16_t 					_resetPin;
  uint16_t _addr;
  uint16_t _lastValue;
};

