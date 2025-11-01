/* USER CODE BEGIN Header */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include <iostream>
#include <stdlib.h>
#include "main.h"
#include "usb_device.h"
#include "usbd_cdc_if.h"
#include <cmsis_os2.h>
#include "CQueueT.h"
#include "frond_io.h"
#include "AD5241.h"
#include "AD5175.h"
#include "AD5272.h"
#include "Protocol.h"
#include "timer.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
//#include "Data.hpp"

uint32_t nSample = 0;

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
extern ADC_HandleTypeDef hadc3;
extern DMA_HandleTypeDef hdma_adc3;
extern TIM_HandleTypeDef htim2;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */

osThreadId_t tidMain;

extern void AnalogInit(void);
extern void parseCmd(CmdPacket_t* p);
extern void dataThread(void* arg);
extern osMessageQueueId_t cmdQueue;

//extern bool bStart;
extern bool setAcquisitionState(bool state);
extern void InitPackets(void);

extern "C" void app_main(void* arg)
{
  const osMessageQueueAttr_t attr = {.name = "cmd"};
	CmdPacket_t cmd, *pCmd;

	std::cout << "Frond started" << std::endl;
	
  tidMain = osThreadGetId();

	cmdQueue = osMessageQueueNew(4, 64, &attr);
	pCmd = &cmd;
	
	// default to OUT channels
	CHA_SELECT_OUT();
	CHB_SELECT_OUT();
	
	EN_MUX_CHA();
	EN_MUX_CHB();
	
  InitPackets();
  AnalogInit();

	// default to output, PGA=1
	GPIOE->BSRR = ((GPIO_PIN_5 | GPIO_PIN_13 | GPIO_PIN_0 | GPIO_PIN_8) << 16) | (GPIO_PIN_6 | GPIO_PIN_14 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_1 | GPIO_PIN_2);

	set_led(STATUS_LED, LED_COLOR_GREEN);
  set_led(BAT_LED, LED_COLOR_GREEN);
	
  osThreadNew(dataThread, NULL, NULL);    // Create application main thread

  while (1)
  {
		osMessageQueueGet(cmdQueue, pCmd, NULL, osWaitForever);
		parseCmd(pCmd);
		
  }

}
/* USER CODE END 0 */


