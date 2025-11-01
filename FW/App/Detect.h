#pragma once
#include "Frond.h"
#include "SensorQueue.h"
#include "cmsis_os2.h"
#include "CQueueT.hpp"
#include "SignalSlotT.hpp"


class cDetect
{
public:
  cDetect();
  ~cDetect();

  void Reset();
  void Init();

  int64_t ProcessData(short2_t* buf, size_t pairs);

  param_t* GetParam() { return &_param; }
	void setRatioThreshold(float r)
	{
		_param.ratioThres =r;
	}
	static void Process(void *context);

private:
  void AddCleanedSample(short2_t data) { osMessageQueuePut(_clipQueue, &data, 0, 1); }

  void process1(short2_t xn);
  void process3(bool popEnable = true);
  void process2(relCmd_t);
  void process4(absCmd_t);
  void processThread();
  void clearQueues();
	void loadParameters();
  uint32_t _process_cnt;
  uint32_t _abs_cnt;
  uint32_t _rel_cnt;
	
	uint32_t _last_tick;   // count (0.2ms tick)
  bool _continue;  // thread flag
  bool _bInitialized;  // resource allocation flag

  config_t _cfg;
  param_t _param;

  relState_t _relState;
  absState_t _absState;
  osMessageQueueId_t _clipQueue; // input, threadsafe queue
  CircularQueueT<relCmd_t, QUEUE_DEPTH> _relCmdQueue; // this queue used in one thread
//  CircularQueueT<absCmd_t, QUEUE_DEPTH> _absCmdQueue;

  sensorQueue_t _sensorQueue0;
  sensorQueue_t _sensorQueue1;

  float2_t* _pBarcode1;
  float2_t* _pBarcode2;
  uint64_t* _pCodeOut;
  uint32_t* _pCodeSequence;

  float2_t _relPos, _absPos;
  MemberSlot<cDetect, short2_t> _slot;        // declare a member slot

  osThreadId_t _thd;
};