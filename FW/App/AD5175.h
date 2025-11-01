#pragma once

#include "stm32h7xx_hal.h"

#define AD5175_I2C_ADDR			(0x2C << 1)

enum ad7175_cmd_code_e
{
  NOP,
  WRITE_RDAC, // 10 bits data
  READ_RDAC,
  STORE_RDAC, // to 50TP
  SOFT_RESET,      // load from 50TP
  READ_MEM,  // 6 bits data (addr), read in next frame
  READ_ADDR, // no data
  WRITE_CTRL,  // serial reg->control reg
  READ_CTRL,   //
  SHUT_DOWN,   // 1 bit: 0 = normal, 1 = shutdown
};
union ad5175_control_reg // 10 bits
{
  struct
  {
    uint16_t enable_50tp: 1;
    uint16_t write_en: 1;  // RDAC
    uint16_t zero: 1;
    uint16_t success_50tp: 1;
    uint16_t zeros:12;
  } bits;
  uint16_t u;
};

union ad5175_cmd_t
{
  ad5175_cmd_t() : u(0) { }
  struct
  {
    uint16_t data:10;
    uint16_t cmd:  4;
    uint16_t zero: 2;
  } bits;
  uint16_t u;  // needs bybte swap before sending
};

class AD5175
{
public:
  AD5175() : _hi2c(nullptr), _address(AD5175_I2C_ADDR)
  {
  }
  explicit AD5175(I2C_HandleTypeDef *hi2c, uint16_t addr, GPIO_TypeDef *port, uint16_t pin) :
     _hi2c(hi2c), _address(addr), _resetPort(port), _resetPin(pin), _lastValue(0x1ff)
  {
  }

  // RDAC
  void write(uint16_t value);
//  uint16_t read();

  // wiper
  void storeWiperSet();
  void softwareReset();
  uint16_t nextFrameRead(uint8_t WiperLocation);

  uint16_t readMemory();

  // control
  void softwareShutdown(uint8_t shtdwn);
  void reset();

private:
  void enable_write();
  uint16_t readControlReg();
  HAL_StatusTypeDef send();
  HAL_StatusTypeDef recv(uint8_t *buf, uint8_t bytes);

  I2C_HandleTypeDef *_hi2c;
  GPIO_TypeDef *_resetPort;
  uint16_t 			_address;
  uint16_t 		  _resetPin;
  uint16_t      _lastValue;
  ad5175_cmd_t  _cmd;
};







