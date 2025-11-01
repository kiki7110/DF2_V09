#include "cmsis_os2.h"
#include "AD5272.h"
#include "timer.h"

__IO HAL_StatusTypeDef rSts5272 = HAL_OK;
__IO HAL_StatusTypeDef wSts5272 = HAL_OK;

static uint8_t tx5272[2] __attribute__((section(".DmaBuffer"), aligned(4)));
static uint8_t rx5272[2] __attribute__((section(".DmaBuffer"), aligned(4)));

uint16_t ad5272_data = 0xaaaa;


AD5272::AD5272(I2C_HandleTypeDef *hi2c, uint16_t addr,  GPIO_TypeDef *port, uint16_t pin) :
   _hi2c(hi2c), _addr(addr), _resetPort(port), _resetPin(pin), _lastValue(0x1ff)  // PON - midscale
{
}

// update RDAC
HAL_StatusTypeDef AD5272::write(uint16_t data)
{
  HAL_StatusTypeDef status = HAL_OK;

  data &= 0x03ff;  // 10 bits
  if (data != _lastValue)
  {
    tx5272[0] = (uint8_t)(AD5272_RDAC_WRITE | (data >> 8));
	  tx5272[1] = (uint8_t)(0x00ff & data);

    if (HAL_OK == (status =  HAL_I2C_Master_Transmit_IT(_hi2c, _addr, tx5272, 2)))
    {
			do { osDelay(1); } while (HAL_I2C_STATE_READY != HAL_I2C_GetState(_hi2c));
      _lastValue = data;
    }
		
		// read back to confirm
		wSts5272 = status = read();
		
  }
  return status;
}


HAL_StatusTypeDef AD5272::read()
{
  HAL_StatusTypeDef status = HAL_OK;
		
	tx5272[0] = 0x08;
	tx5272[1] = 0; // read back, data NC
	
  if (HAL_OK == (status =  HAL_I2C_Master_Transmit_IT(_hi2c, _addr, tx5272, 2)))
	{
		do { osDelay(1); } while (HAL_I2C_STATE_READY != HAL_I2C_GetState(_hi2c));

		status =  HAL_I2C_Master_Receive_IT(_hi2c, _addr | 1, rx5272, 2);
		
		if (HAL_OK == status)
		{
			do { osDelay(1); } while (HAL_I2C_STATE_READY != HAL_I2C_GetState(_hi2c));
			ad5272_data = ((uint16_t)rx5272[0] << 8) | rx5272[1];
		}
	}
	rSts5272 = status;
  return status;
}

// Enable updating RDAC
HAL_StatusTypeDef AD5272::enable_write()
{
  HAL_StatusTypeDef status = HAL_OK;
  tx5272[0] = AD5272_CONTROL_WRITE;
	tx5272[1] = AD5272_RDAC_WIPER_WRITE_ENABLE;

  status =  HAL_I2C_Master_Transmit_IT(_hi2c, _addr, tx5272, 2);
  do { osDelay(1); } while (HAL_I2C_STATE_READY != HAL_I2C_GetState(_hi2c));

	wSts5272 = status;
  return status;
}

void AD5272::reset()
{
  _resetPort->BSRR = (_resetPin << 16);
	osDelay(1);

  _resetPort->BSRR = _resetPin;
  osDelay(1);
  _lastValue = 0x1ff; // mid-scale

  enable_write();
}
