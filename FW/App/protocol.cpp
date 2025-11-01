#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arm_acle.h>
#include "main.h"
#include "usb_device.h"
#include "usbd_cdc_if.h"
#include <cmsis_os2.h>
#include "CQueueT.h"
#include "protocol.h"
#include "clean.h"
#include "stm32h7xx_ll_usb.h"
#include <iostream>

using namespace std;
/*
 PA3 - CHAN_A (AD1_15), PA4  - LDCM_A (AD1_18, current monitor)
 PB1 - CHAN_B (AD2_5),  PF13 - LDCM_B (AD2_2)
 
 PC2_C (PWR_SRC)    ------> ADC3_INP0
 PC3_C (PCB REV)    ------> ADC3_INP1
 */

extern "C" void adc_reset();
extern I2C_HandleTypeDef hi2c1, hi2c2;
extern osThreadId_t tidMain;
extern TIM_HandleTypeDef htim2;
extern ADC_HandleTypeDef hadc1, hadc2, hadc3;
extern void init_calibration(calParam_t *ps);
extern void stop_calibration();

void rawDataCallback(ushort2_t);
extern void calibrationCallback(ushort2_t);

Signal<ushort2_t> sigAdcSample;
FunctionSlot<ushort2_t> slotRaw(&rawDataCallback);
FunctionSlot<ushort2_t> slotCalibration(&calibrationCallback);

osMessageQueueId_t cmdQueue;

ushort2_t adc_data __attribute__((section(".dma_buf"), aligned(4)));
uint32_t isConnected = 0;
uint32_t sampleFreq = 10000;
static uint32_t ndx = 0;
static uint32_t idx = 0;  // idx - index of DMA double buffer, nPack - sequence of acquied packets
static uint32_t nPackIndex = 0, nDataIndex = 0;  // nDataIndex - index of sample being feed into a packet, nPacketIndex - index of current packet in ring buffer
//static uint32_t arr = 199;
//uint32_t auxCh0 = 1, auxCh1 = 4;
static bool noSwap = true;
static bool s_bAcqState = false;
static bool bCalMode = false;

static calParam_t calParam =
{
  10, 300, -7, { 60, 0 }, { 30, 50 }, { 20, 160 }, { { 0, 1023 }, { 0, 255 } }
};

cClean clean;

bool setAcquisitionState(bool state);


//static const uint32_t PGA[8] = {7,3,5,1,6,2,4,0};
const uint32_t PGA_A[8] = {
  GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10,
  GPIO_PIN_8 | GPIO_PIN_9 | (GPIO_PIN_10 << 16),
  (GPIO_PIN_9 << 16) | GPIO_PIN_8 | GPIO_PIN_10,
  GPIO_PIN_8 | ((GPIO_PIN_9 | GPIO_PIN_10) << 16),
  ((GPIO_PIN_8 | GPIO_PIN_9) << 16) | GPIO_PIN_10,
  (GPIO_PIN_8 << 16) | GPIO_PIN_10 | GPIO_PIN_9,
  ((GPIO_PIN_8 | GPIO_PIN_10) << 16) | GPIO_PIN_9,
  (GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10) << 16,
};
const uint32_t PGA_B[8] = {
  GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2,
  GPIO_PIN_0 | GPIO_PIN_1 | (GPIO_PIN_2 << 16),
  (GPIO_PIN_9 << 16) | GPIO_PIN_0 | GPIO_PIN_2,
  GPIO_PIN_0 | ((GPIO_PIN_1 | GPIO_PIN_2) << 16),
  ((GPIO_PIN_0 | GPIO_PIN_1) << 16) | GPIO_PIN_2,
  (GPIO_PIN_0 << 16) | GPIO_PIN_2 | GPIO_PIN_1,
  ((GPIO_PIN_0 | GPIO_PIN_2) << 16) | GPIO_PIN_1,
  (GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2) << 16,
};

static osMessageQueueId_t packetMQ;
static FrondPacket packets[NUM_OF_PACKETS]; //  __attribute__((section(".FastRam"), aligned(4)));

//static bool bSimu = false;
static enum RxState_e : uint8_t
{RX_SYNC, RX_CODE, RX_ZERO, RX_LEN, RX_DATA} rx_state = RX_SYNC;
static CmdPacket_t sCmd;
static int sIdx = 0;

/*----------------------------------------------------------------------------*/
extern "C" void usbRxCallback(uint8_t *p, uint32_t n)
{
  uint8_t k, m, *pData;
  for (int i = 0; i < n; i++)
  {
    k = p[i];
    switch (rx_state)
    {
    case RX_SYNC:
      if (k == SYNC_PATTERN)
      {
        sCmd.sync = k;
        rx_state = RX_CODE;
      }
      break;
    case RX_CODE:
      if (IS_CMD(k))
      {
        sCmd.code = static_cast<CmdCode_e>(k);
        rx_state = RX_ZERO;
      }
      else rx_state = RX_SYNC;
      break;
    case RX_ZERO:
      if (k == 0)
      {
        sCmd.zero = k;
        rx_state = RX_LEN;
      }
      else rx_state = RX_SYNC;
      break;
    case RX_LEN:
      if ((k > 0) && (k <= MAX_PAYLOAD_LEN))
      {
        sCmd.len = m = k;
        pData = &sCmd.data[0];
        rx_state = RX_DATA;
      }
      else rx_state = RX_SYNC;
      break;
    case RX_DATA:
      *pData++ = k;
      if (--m == 0)
      {
        rx_state = RX_SYNC;
        osMessageQueuePut(cmdQueue, &sCmd, 0U, 0);
        break;
      }
    }
  }
  isConnected = 1;
}

static void clearPackets()
{
	for (int i = 0; i < NUM_OF_PACKETS; i++)
		memset(&packets[i].data[0], 0,  SAMPLES_PER_PACKET * sizeof(sample2_t));

	nPackIndex = nDataIndex = 0;

}

void InitPackets(void)
{
  const osMessageQueueAttr_t attr = {.name = "packet"};
  packetMQ = osMessageQueueNew(NUM_OF_PACKETS, sizeof(FrondPacketPtr), &attr);

}

void calibration(calParam_t *param)
{
	cout << "AutoCAL " << ( (param != nullptr)? "Start": "Stop") << endl;
//	USB_FlushTxFifo(USB_OTG_FS, 15);
//  LASER_OFF();
  HAL_TIM_Base_Stop_IT(&htim2);
  HAL_ADCEx_MultiModeStop_DMA(&hadc1);
  HAL_ADC_Stop(&hadc2);

  if (nullptr == param)
  {
    stop_calibration();
    sigAdcSample.Connect(slotRaw);
    TIM2->ARR = (1000000 / sampleFreq) - 1;
    TIM2->CNT = 0;
    TIM2->SR = 0;
  }
  else
  {
    TIM2->ARR = 199;
    TIM2->CNT = 0;
    TIM2->SR = 0;
    ADC1->IER |= ADC_IER_EOSIE;

    progCurrent(CHN_0, 0);
    progCurrent(CHN_1, 0);
    progOffset(CHN_0, 0);
    progOffset(CHN_1, 0);
    LASER_ON();
    sigAdcSample.Connect(slotCalibration);
    init_calibration(param);

//		setAcquisitionState(true);
//		HAL_ADC_Start(&hadc2);
//		HAL_ADCEx_MultiModeStart_DMA(&hadc1, (uint32_t*)adc_data, 2);
//		HAL_TIM_Base_Start_IT(&htim2);
  }
  //while (calibration_not_done) ;
}


bool setAcquisitionState(bool state)
{

  if (state != s_bAcqState)
  {
		clearPackets();
		
    if (true == state)
    {
      LASER_ON();
      nPackIndex = nDataIndex = ndx = idx = 0;
      adc_data.x = adc_data.y = 0;
      memset((void *)&packets[0], 0, NUM_OF_PACKETS * sizeof(FrondPacket));
      osMessageQueueReset(packetMQ);
//			USB_FlushTxFifo(USB_OTG_FS, 15);
      cout << "Start" << endl;
      ADC1->IER |= ADC_IER_EOSIE;
      HAL_ADC_Start(&hadc2);
      HAL_ADCEx_MultiModeStart_DMA(&hadc1, (uint32_t *)&adc_data, 1);
      HAL_TIM_Base_Start_IT(&htim2);
    }
    else
    {
      HAL_TIM_Base_Stop_IT(&htim2);

      HAL_ADCEx_MultiModeStop_DMA(&hadc1);
      HAL_ADC_Stop(&hadc2);

      cout << "Stop" << endl;
      TIM2->CNT = 0;
      TIM2->SR = 0;
      __HAL_ADC_CLEAR_FLAG(&hadc1, (ADC_FLAG_EOC | ADC_FLAG_EOS | ADC_FLAG_OVR));
      __HAL_ADC_CLEAR_FLAG(&hadc2, (ADC_FLAG_EOC | ADC_FLAG_EOS | ADC_FLAG_OVR));
      LASER_OFF();
    }
    s_bAcqState = state;
  }
  return s_bAcqState;
}

/// ---- start/stop data acquisition & streaming ----////
static void stateCmd(bool state)
{

  if (state != s_bAcqState)
  {
    setAcquisitionState(state);
  }
}


// Sampling frequency, only allowed while not acquiring
// TIM2 is running at 1Mhz
static void samplingRateCmd(uint32_t hz)
{
	cout << "SampleRate " << hz << endl;
  //TIM2 is 1Mhz
  if ((hz >= 1000) && (hz <= 50000) && (hz != sampleFreq))
  {
    sampleFreq = hz;
    TIM2->ARR = (1000000 / hz) - 1;
    TIM2->CNT = 0;

//    for (int i = 0; i < NUM_OF_PACKETS; i++)
//    {
//      packets[i].sampleHz = sampleFreq;
//    }
  }
}

//// LD current: 0 - 1023
static void currentCmd(CurrentCmd_t *p)
{
	cout << "CURRENT " << (uint32_t)p->chn << " = " << p->value << endl;
#if HAS_I2C
  bool prevState = s_bAcqState;

  if (p->value < 1024)
  {
//		setAcquisitionState(false);
    progCurrent(p->chn, p->value);
// 		setAcquisitionState(prevState);
  }
#endif
}

/// AD5241 offset 0 - 255
static void offsetCmd(OffsetCmd_t *p)
{
	cout << "OFFSET " << (uint32_t)p->chn << " = " << p->value << endl;
#if HAS_I2C
  char *end;

  bool prevState = s_bAcqState;

//		setAcquisitionState(false);
  progOffset(p->chn, p->value);
//		setAcquisitionState(prevState);
#endif
}

/// AD5175: 0 - 1023
static void gainCmd(GainCmd_t *p)
{
	cout << "GAIN " << (uint32_t)p->chn << " = " << p->value << endl;
#if HAS_I2C

  bool prevState = s_bAcqState;

  if (p->value < 1024)
  {
//		setAcquisitionState(false);
    progGain(p->chn, (uint16_t)p->value);
//		setAcquisitionState(prevState);
  }
#endif
}

static void laserCmd(bool enable)
{
	cout << "LASER " << ((enable)? "ON" : "OFF") << endl;

	(enable)? LASER_ON(): LASER_OFF();
}

static void scriptCmd(ScriptCmd_t *param)
{
	cout << "Script line " <<  endl;
#if HAS_I2C
  progCurrent(CHN_0, (uint16_t)(param->current0 & 0x3ff));
  progCurrent(CHN_1, (uint16_t)(param->current1 & 0x3ff));
  progGain(CHN_0, (uint16_t)(param->gain0 & 0x3ff));
  progGain(CHN_1, (uint16_t)(param->gain1 & 0x3ff));
  progOffset(CHN_0, (uint8_t)(param->offset0 & 0xff));
  progOffset(CHN_1, (uint8_t)(param->offset1 & 0xff));
#endif
}


// this can only be done while not acquiring
static void swapChannelCmd(bool swap)
{
//  uint32_t seq[2] = {ADC_SEQ3_SWAP, ADC_SEQ3_NOSWAP};
//  n = (n == 0)? 1 : 0;
	cout << "SWAP CHN" << ((swap)? "TRUE" : "FALSE") << endl;

//  ADC3->SQR3 = seq[n];
  noSwap = (swap) ? false : true;
}

static void  calModeCmd(bool mode)
{
	cout << "CAL MODE " << ((mode)? "TRUE" : "FALSE") << endl;
  bCalMode	= mode;
}

// MUX for input signals
static void  muxCmd(uint8_t n)
{
  /*  (A1)PE5/PE13,  (A0)PE6/PE14 - CHN   
      0					      0          IA
      1					 			0          OFS
      0					 			1          OUT
      1					 			1          DTIA
  */
	cout << "MUX= " << (uint32_t)n << endl;
  switch (n)
  {
  case 0: // x_IA (A0 = A1 = 0)
    GPIOE->BSRR = (GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_13 | GPIO_PIN_14) << 16;
    break;
  case 1: // x_OFS (A0 = 0, A1 = 1)
    GPIOE->BSRR = ((GPIO_PIN_6 | GPIO_PIN_14) << 16) | (GPIO_PIN_3 | GPIO_PIN_13);
    break;
  case 2: // x_OUT (A0 = 0, A1 = 1)
    GPIOE->BSRR = ((GPIO_PIN_5 | GPIO_PIN_13) << 16) | (GPIO_PIN_6 | GPIO_PIN_14);
    break;
  case 3: // x_DITA (A0 = A1 = 1)
    GPIOE->BSRR = (GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_13 | GPIO_PIN_14);
    break;
  }
}

static void  pgaCmd(PgaCmd_t *p)
{
	cout << "PGA " << (uint32_t)p->chn << ((p->value != 0)? "TRUE" : "FALSE") << endl;
  if (p->chn == CHN_0) 
		GPIOE->BSRR = PGA_A[p->value];
  else 
		GPIOE->BSRR = PGA_B[p->value];
}

static void switchData(uint8_t n)
{
	switch (n)
	{
		default:
		case 0: sigAdcSample.Connect(slotRaw);  break;
		case 1: sigAdcSample.Connect(clean.getSlot());  break;
		//case 2: ; break;  //detection not implemented
	}
}


static void setCleanParam(cleanParam_t* param)
{
	clean.Init(param);
}


// parse commands received from USB
void parseCmd(CmdPacket_t *p)  // 'p' points to 'data' of command packet
{
  switch (p->code)
  {
  case CMD_STATE:
    setAcquisitionState(p->data[0] != 0); break;
  case CMD_RATE:
    samplingRateCmd(*(uint32_t *)&p->data[0]); break;
  case CMD_SWAP:
    swapChannelCmd(p->data[0] != 0); break;
  case CMD_LASER:
    laserCmd(p->data[0] != 0); break;
  case CMD_CURR:
    currentCmd((CurrentCmd_t *)&p->data[0]); break;
  case CMD_GAIN:
    gainCmd((GainCmd_t *)&p->data[0]); break;
  case CMD_OFFSET:
    offsetCmd((OffsetCmd_t *)&p->data[0]); break;
  case CMD_SCRIPT:
    scriptCmd((ScriptCmd_t *)&p->data[0]); break;  // script_line
  case CMD_MODE:
    calModeCmd(p->data[0] != 0); break;
  case CMD_MUX :
    muxCmd(p->data[0]); break;
  case CMD_PGA:
    pgaCmd((PgaCmd_t *)&p->data[0]); break;
  case CMD_AUTO:
    calibration((calParam_t *)&p->data[0]); break;
  case CMD_CANCEL:
    calibration(nullptr); break;
	case CMD_SWITCH: 
		setAcquisitionState(false);
		clearPackets();
		switchData(p->data[0]); 
	break;
	case CMD_CLEANPARAM: setCleanParam((cleanParam_t*)&p->data[0]); break;
	case CMD_DETECTPARAM: default: break;
  }
}
/* USER CODE END PFP */

void dataThread(void *arg)
{
  FrondPacketPtr pPacket = NULL;

	sigAdcSample.Connect(slotRaw);   // default

  while (1)
  {
    osMessageQueueGet(packetMQ, &pPacket, NULL, osWaitForever);
		CDC_Transmit_FS((uint8_t*)pPacket, sizeof(FrondPacket));
		osDelay(1);
  }
}

//__attribute__((section(".ITCM")))
void rawDataCallback(ushort2_t sample)
{
  FrondPacket *packet = &packets[nPackIndex % NUM_OF_PACKETS];
//	sample2_t sample(data.x, data.y);
	
  packet->data[nDataIndex] = sample;

  if (++nDataIndex == SAMPLES_PER_PACKET)
  {
    nPackIndex++;
    nDataIndex = 0;
		
		if (!bCalMode || nPackIndex >= 2)  // skip 1st 2 packets
			osMessageQueuePut(packetMQ, &packet, NULL, 0);

  }
}

void cleanDataCallback(ushort2_t sample)
{
  FrondPacket *packet = &packets[nPackIndex % NUM_OF_PACKETS];

  packet->data[nDataIndex] = sample; 

  if (++nDataIndex == SAMPLES_PER_PACKET)
  {
    nPackIndex++;
    nDataIndex = 0;
  }
	osMessageQueuePut(packetMQ, &packet, NULL, 0);
}


//----------------- ISR callbacks    ----------------------------------------//
/* adc_data:
  [0] - CHX	
  [1] - CHY
  [2] - LDCM_X
  [3] - LDCM_Y
*/
//__attribute__((section(".ITCM")))
extern "C" void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
	ushort2_t sample = adc_data;

  sigAdcSample.Emit(sample);
}


