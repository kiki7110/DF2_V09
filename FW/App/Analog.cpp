#include "main.h"
#include "AD5241.h"
#include "AD5175.h"
#include "AD5272.h"
#include "protocol.h"
#include "frond_io.h"
#include <iostream>
using namespace std;

// time (ms) until laser current stablizes after adjusting
#define CURRENT_DELAY		100

extern I2C_HandleTypeDef hi2c1, hi2c2;
extern void MX_I2C1_Init(void);
extern void MX_I2C2_Init(void);

typedef struct
{
	AD5241 pot1;
	AD5175 pot2;
	AD5272 pot3;
} i2c_chain_t;

struct ChannelControl_t
{
	AD5272 current;
	AD5241 offset;
	AD5175 gain;
}  chnCtrl[2] =
{
	{
		AD5272(&hi2c1, AD5272_I2C_ADDR, I2C1_CUR_RESETn_GPIO_Port, I2C1_CUR_RESETn_Pin),
		AD5241(&hi2c1, AD5241_I2C_ADDR),
		AD5175(&hi2c1, AD5175_I2C_ADDR, I2C1_GAIN_RESETn_GPIO_Port, I2C1_GAIN_RESETn_Pin),
	},
	{
		AD5272(&hi2c2, AD5272_I2C_ADDR, I2C2_CUR_RESETn_GPIO_Port, I2C2_CUR_RESETn_Pin),
		AD5241(&hi2c2, AD5241_I2C_ADDR),
		AD5175(&hi2c2, AD5175_I2C_ADDR, I2C2_GAIN_RESETn_GPIO_Port, I2C2_GAIN_RESETn_Pin),
	},
};

void AnalogInit(void)
{
	CHB_SELECT_OUT();
	CHB_SELECT_OUT();

#if HAS_I2C	
	for (int i = 0; i < 2; i++)
	{
		chnCtrl[i].current.reset();   // current
		osDelay(1);
		chnCtrl[i].offset.zeroAll();  // offset
		osDelay(1);
//		chnCtrl[i].offset.write(128);
//		osDelay(1);
		chnCtrl[i].gain.reset();      // gain
		osDelay(1);
//		chnCtrl[i].gain.write(0);
//		osDelay(1);
//		chnCtrl[i].current.write(0);
		osDelay(1);
		chnCtrl[i].offset.write(0);      // offset
		osDelay(1);
	}
#endif	
}

void progCurrent(channel_e chn, uint16_t value)
{
//	cout << "Current " << (int)chn << " = " << value << endl;
	chnCtrl[chn].current.write(value);
	osDelay(CURRENT_DELAY);
}
void progOffset(channel_e chn, uint8_t value)
{
//	cout << "Offset " << (int)chn << " = " << (uint32_t)value << endl;
	chnCtrl[chn].offset.write(value);
}
void progGain(channel_e chn, uint16_t value)
{
	chnCtrl[chn].gain.write(value);
}

/***********************************************************************************************/

extern "C" void HAL_I2C_MasterTxCpltCallback(I2C_HandleTypeDef *hi2c)
{
	__DMB(); __DSB();
}
extern "C" void HAL_I2C_MasterRxCpltCallback(I2C_HandleTypeDef *hi2c)
{
	__DMB(); __DSB();
}
extern "C" void HAL_I2C_AddrCallback(I2C_HandleTypeDef *hi2c, uint8_t TransferDirection, uint16_t AddrMatchCode)
{
	__DMB(); __DSB();
}
extern "C" void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *hi2c)
{
	I2C_TypeDef* I2C = hi2c->Instance;
	
  SET_BIT(I2C->CR2, I2C_CR2_STOP);
	__DMB(); __DSB();
  CLEAR_BIT(I2C->CR1, I2C_CR1_PE);
	__DMB(); __DSB();
  SET_BIT(I2C->CR1, I2C_CR1_PE);
	__DMB(); __DSB();
}
