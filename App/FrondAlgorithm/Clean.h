#pragma once
#include <thread>
#include <mutex>
#include <queue>
#include <string>
#include <condition_variable>
#include <chrono>

#include "utility.h"
#include "Detect.h"

class cClean
{
public:
  cClean();
  ~cClean();

  void Init(string& baseDir, config_t& cfg, cDetect* detect);
  void Reset();


  // 
  template <typename T> void Process(T* buf, int32_t nPairs)
  {
    for (int i = 0; i < nPairs; i++)
    {
      ushort2_t sample(buf[i]);
      _adcQueue.push(sample);
    }

  }

  void EnableArchiving(string);
  void CloseArchive()
  {
      if (nullptr != _fpClean)
      {
        fflush(_fpClean);
        fclose(_fpClean);
      }
  }
  cleanParam_t* GetCleanParamPtr() { return &_cleanParam; }
  void GetThreaholds(float2_t* t)
  {
    t->x = _cleanState.thresCh[0];
    t->y = _cleanState.thresCh[1];
  }
   
private:
  cleanParam_t _cleanParam;      // input parameters
  cleanState_t _cleanState;      // state parameters
  BlockingQueue<ushort2_t> _adcQueue;     // input from board
  //BlockingQueue<short2_t> _clipQueue;     // output to detection process, shared
  deque<ushort2_t> _medianQueue;
  deque<float2_t> _filterQueue;
  std::atomic_uint32_t _adc_cnt;
  std::atomic_uint32_t _clean_cnt;
  std::thread _thd;
  bool _bInitialized;
  std::atomic_bool _bContinue;
  FILE* _fpClean;
  cDetect* _pDetect;
  string _baseFolder;

  void insertionSort(unsigned int* array, int size);
  void insertSample(unsigned int* array, int size, unsigned short xn);
  void resetClean();
  void initClean();
  void initCoef();
  void cleanProcess0(ushort2_t xn);
  void cleanProcess1(ushort2_t);
  void cleanProcess2(float2_t);
  void processThread();
  //static  void __cdecl CleanProcess(void*);

};
