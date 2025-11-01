#include "cmsis_os2.h"
#include "AD5241.h"
#include "timer.h"

__IO HAL_StatusTypeDef rSts5241 = HAL_OK;
__IO HAL_StatusTypeDef wSts5241 = HAL_OK;

static uint8_t tx5241[2] __attribute__((section(".DmaBuffer"), aligned(4)));
static uint8_t rx5241[2] __attribute__((section(".DmaBuffer"), aligned(4)));
uint8_t ad5241_data;

HAL_StatusTypeDef AD5241::zeroAll()
{
  _cmd.u = 0;

  return send();

}

HAL_StatusTypeDef AD5241::write(const uint8_t value)
{
  HAL_StatusTypeDef status = HAL_OK;

	ad5241_data = 0xaa;	
  // clear RESET and SD, keep O1&O2
  if (_lastValue != value)
  {
    _cmd.bits.midscale_rst = _cmd.bits.shut_down = 0;
    _cmd.bits.data = value;
    if (HAL_OK == (status = send())) 
		{
			_lastValue = value;
		  status = HAL_I2C_Master_Receive_IT(_hi2c, _address | 1, rx5241, 1);
			do { osDelay(1); } while (HAL_I2C_STATE_READY != HAL_I2C_GetState(_hi2c));
			rSts5241 = status;
		}
  }
  return status;
}

HAL_StatusTypeDef AD5241::write_terminal(const uint8_t value, const uint8_t O1, const uint8_t O2)
{

  _cmd.bits.midscale_rst = _cmd.bits.shut_down = 0;
  _cmd.bits.O1 = (O1 == 0) ? 0 : 1;
  _cmd.bits.O2 = (O2 == 0) ? 0 : 1;
  _cmd.bits.data = value;

  _lastValue = value;
  return send();
}

HAL_StatusTypeDef AD5241::setO1(const uint8_t value)
{
  _cmd.bits.midscale_rst = _cmd.bits.shut_down = 0;
  _cmd.bits.O1 = (value == 0) ? 0 : 1;

  return send();
}

HAL_StatusTypeDef AD5241::setO2(const uint8_t value)
{
  _cmd.bits.midscale_rst = _cmd.bits.shut_down = 0;
  _cmd.bits.O1 = (value == 0) ? 0 : 1;

  return send();
}

uint8_t AD5241::getO1()
{
  return _cmd.bits.O1;
}

uint8_t AD5241::getO2()
{
  return _cmd.bits.O2;
}

uint8_t AD5241::read()
{
  return _lastValue;
}

uint8_t AD5241::readBackRegister()
{
  *(uint16_t*)rx5241 = 0xa5a5;

  HAL_I2C_Master_Receive_IT(_hi2c, _address, rx5241, 1);
  do { osDelay(1); } while (HAL_I2C_STATE_READY != HAL_I2C_GetState(_hi2c));

  return rx5241[0];
}

HAL_StatusTypeDef AD5241::midScaleReset()
{
  _cmd.bits.midscale_rst = 1;
  _cmd.bits.shut_down = 0;
  _cmd.bits.data = 0x7f;

  return send();
}

HAL_StatusTypeDef AD5241::shutDown()
{
  _cmd.u = 0;
  _cmd.bits.shut_down = 0;

  return send();

}

//////////////////////////////////////////////////////////
HAL_StatusTypeDef AD5241::send()
{
  HAL_StatusTypeDef status = HAL_OK;
  tx5241[0] = (uint8_t)(_cmd.u >> 8);
  tx5241[1] = (uint8_t)(_cmd.u & 0x0ff);
	
  status = HAL_I2C_Master_Transmit_IT(_hi2c, _address, tx5241, 2); //, 10);
  do { osDelay(1); } while (HAL_I2C_STATE_READY != HAL_I2C_GetState(_hi2c));

	wSts5241 = status;
  return status;
}

// -- END OF FILE --
