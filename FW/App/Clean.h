#pragma once
#include "stm32h7xx_hal.h"
#include "cmsis_os2.h"
#include "SignalSlotT.hpp"
#include "Frond.h"

class cClean 
{
public:
  cClean();
  ~cClean();

	void Init(cleanParam_t*);
  void Reset();

  cleanParam_t* GetCleanParamPtr();
	void setThresholds(ushort2_t& t, uint8_t chn);
  void GetThreaholds(float2_t* t);
	ISlot<ushort2_t>& getSlot();
  void onSample(ushort2_t sample);
	
private:
	uint64_t* _stack;
  uint32_t _adc_cnt;
	uint32_t _start_tick;  // count (0.2ms tick)
	MemberSlot<cClean, ushort2_t> _slotAdcData;
  osThreadId_t _thd;
  osSemaphoreId_t _sem;
  bool _bInitialized;
  bool _bContinue;
  cleanParam_t _cleanParam;      // input parameters
  cleanState_t _cleanState;      // state parameters

  osMessageQueueId_t _adcQueue;  // input from board, thread-safe queue


	void insertionSort(unsigned int* array, int size);
  void insertSample(unsigned int* array, int size, unsigned short xn);
  void resetClean();
  void initClean();
  void initCoef();
  void cleanProcess0(ushort2_t xn);
  void cleanProcess1(ushort2_t);
  void cleanProcess2(float2_t);

	void cleanLoop();
  static void processThread(void*);

};
