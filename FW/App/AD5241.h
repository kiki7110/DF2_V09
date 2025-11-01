#pragma once

#include "stm32h7xx_hal.h"

#define AS524X_OK       0
#define AS524X_ERROR    0xff

#define AD5241_I2C_ADDR			(0x2e << 1)

union ad5241_cmd_t
{
  ad5241_cmd_t(uint16_t val) : u(val) { }
  struct
  {
    uint16_t data: 8;
    uint16_t not_care:3;
    uint16_t O2;
    uint16_t O1;
    uint16_t shut_down;
    uint16_t midscale_rst: 1;
    uint16_t zero:1; // always zero
  } bits;
  uint16_t u;
};

class AD5241
{
public:

  AD5241() : _hi2c(nullptr), _address(AD5241_I2C_ADDR), _lastValue(0x7f), _cmd(0x7f)
  {
  }

  explicit AD5241(I2C_HandleTypeDef *hi2c, const uint8_t addr) :
     _hi2c(hi2c), _address(addr), _lastValue { 0x7f}, _cmd(0x7f)
  {
  }

  HAL_StatusTypeDef zeroAll();

  // rdac
  uint8_t read();
  uint8_t readBackRegister();  // returns the last value written in register.


  HAL_StatusTypeDef write(const uint8_t); // rdac value
  HAL_StatusTypeDef write_terminal(const uint8_t, const uint8_t, const uint8_t); // rdac value O1 O2

  HAL_StatusTypeDef setO1(const uint8_t);
  HAL_StatusTypeDef setO2(const uint8_t);
  uint8_t getO1();
  uint8_t getO2();

  // rdac
  HAL_StatusTypeDef midScaleReset();
  //
  HAL_StatusTypeDef shutDown();

private:
  HAL_StatusTypeDef send();

  I2C_HandleTypeDef *_hi2c;
  uint8_t _address;
  uint8_t _lastValue;
  ad5241_cmd_t _cmd;
};

