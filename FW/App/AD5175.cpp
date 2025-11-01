#include "cmsis_os2.h"
#include "AD5175.h"
#include "timer.h"

/*
50 Times Programmable Wiper Location Address
*/
#define	wiperLocation_1		0x01            //1	 programmed wiper location
#define	wiperLocation_2		0x02            //2	 programmed wiper location
#define	wiperLocation_3		0x03            //3	 programmed wiper location
#define	wiperLocation_4		0x04            //4	 programmed wiper location
#define	wiperLocation_5		0x05            //5	 programmed wiper location
#define	wiperLocation_6		0x06            //6	 programmed wiper location
#define	wiperLocation_7		0x07            //7	 programmed wiper location
#define	wiperLocation_8		0x08            //8	 programmed wiper location
#define	wiperLocation_9		0x09            //9	 programmed wiper location
#define	wiperLocation_10	0x0A            //10 programmed wiper location
#define	wiperLocation_11	0x0B            //11 programmed wiper location
#define	wiperLocation_12	0x0C            //12 programmed wiper location
#define	wiperLocation_13	0x0D            //13 programmed wiper location
#define	wiperLocation_14	0x0E            //14 programmed wiper location
#define	wiperLocation_15	0x0F            //15 programmed wiper location
#define	wiperLocation_16	0x10            //16 programmed wiper location
#define	wiperLocation_17	0x11            //17 programmed wiper location
#define	wiperLocation_18	0x12            //18 programmed wiper location
#define	wiperLocation_19	0x13            //19 programmed wiper location
#define	wiperLocation_20	0x14            //20 programmed wiper location
#define	wiperLocation_21	0x15            //21 programmed wiper location
#define	wiperLocation_22	0x16            //22 programmed wiper location
#define	wiperLocation_23	0x17            //23 programmed wiper location
#define	wiperLocation_24	0x18            //24 programmed wiper location
#define	wiperLocation_25	0x19            //25 programmed wiper location
#define	wiperLocation_26	0x1A            //26 programmed wiper location
#define	wiperLocation_27	0x1B            //27 programmed wiper location
#define	wiperLocation_28	0x1C            //28 programmed wiper location
#define	wiperLocation_29	0x1D            //29 programmed wiper location
#define	wiperLocation_30	0x1E            //30 programmed wiper location
#define	wiperLocation_31	0x1F            //31 programmed wiper location
#define	wiperLocation_32	0x20            //32 programmed wiper location
#define	wiperLocation_33	0x21            //33 programmed wiper location
#define	wiperLocation_34	0x22            //34 programmed wiper location
#define	wiperLocation_35	0x23            //35 programmed wiper location
#define	wiperLocation_36	0x24            //36 programmed wiper location
#define	wiperLocation_37	0x25            //37 programmed wiper location
#define	wiperLocation_38	0x26            //38 programmed wiper location
#define	wiperLocation_39	0x27            //39 programmed wiper location
#define	wiperLocation_40	0x28            //40 programmed wiper location
#define	wiperLocation_41	0x29            //41 programmed wiper location
#define	wiperLocation_42	0x2A            //42 programmed wiper location
#define	wiperLocation_43	0x2B            //43 programmed wiper location
#define	wiperLocation_44	0x2C            //44 programmed wiper location
#define	wiperLocation_45	0x2D            //45 programmed wiper location
#define	wiperLocation_46	0x2E            //46 programmed wiper location
#define	wiperLocation_47	0x2F            //47 programmed wiper location
#define	wiperLocation_48	0x30            //48 programmed wiper location
#define	wiperLocation_49	0x31            //49 programmed wiper location
#define	wiperLocation_50	0x32            //50 programmed wiper location

__IO HAL_StatusTypeDef rSts5175 = HAL_OK;
__IO HAL_StatusTypeDef wSts5175 = HAL_OK;

__IO uint16_t ad5175_data;

static uint8_t tx5175[2] __attribute__((section(".DmaBuffer"), aligned(4)));
static uint8_t rx5175[2] __attribute__((section(".DmaBuffer"), aligned(4)));

/*-------------------------------------*/
void AD5175::write(uint16_t data)
{
  HAL_StatusTypeDef status;

  _cmd.bits.cmd = WRITE_RDAC;
  _cmd.bits.data = data;

  status = send();
	if (status == HAL_OK)
	{
		data= 0;
    if (HAL_OK == recv((uint8_t*)&data, 2))
		{
			ad5175_data =  __REVSH(data); //((buf[0] << 8) | (buf[1] << 1));
		}
	}
}

//uint16_t AD5175::read()
//{
//  HAL_StatusTypeDef status;
//  uint16_t data = 0;

//  _cmd.bits.cmd = READ_RDAC;

//  if (HAL_OK == send())
//  {
//    status = recv((uint8_t*)&data, 2);
//  }
//  ad5175_data =  __REVSH(data); //((buf[0] << 8) | (buf[1] << 1));
//	return ad5175_data;
//}

void AD5175::storeWiperSet()
{
  HAL_StatusTypeDef status;

  _cmd.bits.cmd = STORE_RDAC;

  status = send();

}

void AD5175::softwareReset()
{
  HAL_StatusTypeDef status;

  _lastValue = 0x1ff;

  _cmd.bits.cmd = SOFT_RESET;

  status = send();
}

uint16_t AD5175::nextFrameRead(uint8_t WiperLocation)
{
  HAL_StatusTypeDef status;
  uint8_t buf[2];

  _cmd.bits.cmd = READ_MEM;
  _cmd.bits.data = WiperLocation;

  send();
  recv(buf, 2);
  return ((buf[0] << 8) | (buf[1] << 1));
}

uint16_t AD5175::readMemory()
{
  HAL_StatusTypeDef status;
  uint8_t buf[2];

  _cmd.bits.cmd = READ_ADDR;

  status = send();
  status = recv(&buf[0], 2);

  return ((buf[0] << 8) | (buf[1] << 1));
}

void AD5175::enable_write()
{
  HAL_StatusTypeDef status;

  _cmd.bits.cmd = WRITE_CTRL;
  _cmd.bits.data = 3;   // enable RDAC update & 50TP

  status = send();
}

uint16_t AD5175::readControlReg()
{
  HAL_StatusTypeDef status;
  uint8_t buf[2];

  _cmd.bits.cmd = READ_CTRL;

  status = send();
  status = recv(&buf[0], 2);
  return ((buf[0] << 8) | (buf[1] << 1));
}


void AD5175::softwareShutdown(uint8_t shtdwn)
{
  HAL_StatusTypeDef status;

  _cmd.bits.cmd = SHUT_DOWN;
  _cmd.bits.data = (shtdwn == 0) ? 0 : 1;
  status = send();
}

//   LOW level routines
void AD5175::reset()
{
  _resetPort->BSRR = (_resetPin << 16);
	osDelay(1);

  _resetPort->BSRR = _resetPin;
  _lastValue = 0x1ff;
	osDelay(1);

  enable_write();
}

HAL_StatusTypeDef AD5175::send()
{
  tx5175[0] = (uint8_t)(_cmd.u >> 8);
	tx5175[1] = (uint8_t)(_cmd.u & 0x0ff);;

  HAL_StatusTypeDef status = HAL_I2C_Master_Transmit_IT(_hi2c, _address, tx5175, 2);
  do { osDelay(1); } while (HAL_I2C_STATE_READY != HAL_I2C_GetState(_hi2c));
	
	wSts5175 = status;

  return status;
}
HAL_StatusTypeDef AD5175::recv(uint8_t *pData, uint8_t bytes)
{
  HAL_StatusTypeDef status;
	
	*(uint16_t*)rx5175 = 0;

  _cmd.bits.cmd =READ_RDAC;
  _cmd.bits.data = 0;

	status = send();
	if (HAL_OK == status)
	{
		status = HAL_I2C_Master_Receive_IT(_hi2c, _address, &rx5175[0], bytes); //, 10);
		
		if (status == HAL_OK)
		{
			do {osDelay(1); } while (HAL_I2C_STATE_READY != HAL_I2C_GetState(_hi2c));
			pData[0] = rx5175[0];
			pData[1] = rx5175[1];
		}
	}
	rSts5175 = status;
	
  return status;
}

