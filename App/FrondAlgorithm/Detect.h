#pragma once
#include <thread>
#include <mutex>
#include <queue>
#include <string>
#include <condition_variable>
#include <chrono>

#include "utility.h"
#include "SensorQueue.h"
#include "SignalSlotT.hpp"


typedef void(__stdcall* RelativeCallback)(float);
typedef void(__stdcall* AbsoluteCallback)(float, int32_t);


class cDetect
{
public:
  cDetect();
  ~cDetect();

  void Reset();
  void Init(string& baseDir, config_t& cfg);
  void EnableArchiving(string& name_no_ext);
  void CloseArchive()
  {
 
    if (nullptr != _fpRelOut)
    {
      fflush(_fpRelOut);
      fclose(_fpRelOut);
    }
    if (nullptr != _fpAbsOut)
    {
      fflush(_fpAbsOut);
      fclose(_fpAbsOut);
    }

  }

  void AddCleanedSample(ushort2_t& data) { _clipQueue.push(data); }
  
  int64_t ProcessData(ushort2_t* buf, size_t pairs);
  void LoadParameterFile(string folder);

  param_t* GetParam() { return &_param; }
private:

  void process1(ushort2_t xn);
  void process3(bool popEnable = true);
  void process2(relCmd_t);
  void process4(absCmd_t);
  void processThread();
  void clearQueues();

  //void updatePosition(float2_t rel);
  //static void __cdecl Process(void*);

  FILE* _fpRelOut;
  FILE* _fpAbsOut;
  std::atomic_uint32_t _process_cnt;
  std::atomic_bool _continue;  // thread flag
  bool _bInitialized;  // resource allocation flag
  string _baseFolder;

  config_t _cfg;
  param_t _param;

  relState_t _relState;
  absState_t _absState;
  BlockingQueue<ushort2_t> _clipQueue; // input
  deque<relCmd_t> _relCmdQueue;
  deque<absCmd_t> _absCmdQueue;

  //queue<float2_t> _outRelativeQueue;

  sensorQueue_t _sensorQueue0;
  sensorQueue_t _sensorQueue1;

  float2_t* _pBarcode1;
  float2_t* _pBarcode2;
  uint64_t* _pCodeOut;
  uint32_t* _pCodeSequence;

  float2_t _relPos, _absPos;
  

  thread _thd;
};