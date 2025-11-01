#pragma once
#include <thread>
#include <mutex>
#include <queue>
#include <deque>
#include <string>
#include <condition_variable>
#include <chrono>

using namespace std;
#define MAX_MATCH_SIZE 50

struct char2_t
{
  int8_t x;
  int8_t y;
  char2_t() : x(0), y(0) {}
  char2_t(int8_t a, int8_t b) : x(a), y(b) {}
  char2_t(const char2_t& src) { x = src.x; y = src.y; }

};
struct byte2_t
{
  uint8_t x;
  uint8_t y;
  byte2_t() : x(0), y(0) {}
  byte2_t(uint8_t a, uint8_t b) : x(a), y(b) {}
  byte2_t(const byte2_t& src) { x = src.x; y = src.y; }

};

struct short2_t  
{
  int16_t x;
  int16_t y;

  short2_t(): x(0), y(0) { }
  short2_t(int16_t a, int16_t b): x(a), y(b) { }
  short2_t(const short2_t& src) { x = src.x; y = src.y; }
  short2_t(const byte2_t& b2)
  {
    x = b2.x << 7;   
    y = b2.y << 7;
  }
  short2_t(char2_t& b2)
  {
    x = b2.x << 8;  
    y = b2.y << 8;
  }
};

struct ushort2_t
{
  uint16_t x;
  uint16_t y;
  ushort2_t() : x(0), y(0) { }
  ushort2_t(uint16_t a, uint16_t b) : x(a), y(b) { }
  ushort2_t(const ushort2_t& src) { x = src.x; y = src.y; }
  // expand
  ushort2_t(const byte2_t& b2)
  {
    x = b2.x << 8;
    y = b2.y << 8;
  }

};

struct float2_t 
{
  float_t x;
  float_t y;
  float2_t() : x(0.0f), y(0.0f) { }
  float2_t(float a, float b) : x(a), y(b) { }
  float2_t(const float2_t& src) { x = src.x; y = src.y; }

  float2_t(ushort2_t xn, float s) 
  {
    x = xn.x * s;
    y = xn.y * s;
  }

};

struct float3_t{
  float x;
  float y;
  uint32_t z; //lock count

  float3_t() : x(0.0f), y(0.0f), z(0) { }
  float3_t(float a, float b, uint32_t c) : x(a), y(b), z(c) { }
  float3_t(const float3_t& src) { x = src.x; y = src.y; z = src.z;  }

} ;

struct int2_t
{
  int32_t x;
  int32_t y;
  int2_t() : x(0), y(0) { }
  int2_t(int32_t a, int32_t b) : x(a), y(b) { }
  int2_t(const int2_t& src) { x = src.x; y = src.y; }

};


struct param_t
{
  float_t adcFs_KHz;
  int32_t adcThreshold_0_1;
  int32_t adcThreshold_1_0;

  int32_t hiResEnable;
  int32_t nBarcode1;
  int32_t nBarcode2;

  int32_t nCodeSequence;
  int32_t nCodeOut;
  int32_t nmatch;
  float_t ratioThres;
  int32_t errorCorrect;
  int nLock;
  int relOffset;
};

// From cleaning process
struct pre_state_t
{
  int inputCnt;

  int prevCh0Level;
  int prevCh1Level;

  int tCnt;
  int prevState;
  int prevDir;
  int prevPos;
  float prevPos2;

} ;

struct pre_cmd_t
{
  int timeCnt;
  int state;
  int dir;
  int cntInc;
  int tCnt;
  float cntInc2;
  int posIndex;
  float posIndex2;
} ;

 struct cleanParam_t
 {
  float Qadc;         // input
  float adcFs_KHz;    // input
  float tmedian_ms;   // input, 0 disables
  float tfilter_ms;   // input, 0 disables
  ushort2_t initLevelCh[2];   // channel 0 initial level, [low high]
  float levelIirCoef;
  float levelClipFactor;
} ;

struct cleanState_t
{
  unsigned int* sort0;   // medianROS x 1
  unsigned int* sort1;   // medianROS x 1

  int medianROS;
  int medianCenterIndex;
  int medianInputCnt;
  int medianOutputCnt;

  float* filterCoef;     // filterROS x 1
  float2_t* filterData;  // filterROS x 1
  int filterHead;         // points to next available entry (for latest data)
  int filterTail;         // points to earliest data
  int filterROS;
  int filterCenterIndex;
  int filterInputCnt;
  int filterOutputCnt;

  float2_t levelCh[2];
  float2_t levelIirCh[2];
  float thresCh[2];
};

struct relCmd_t
{
  int32_t timeCnt;
  int32_t state;
  int32_t dir;
  int32_t cntInc;
  int32_t tCnt;
  float_t cntInc2;
  int32_t posIndex;
  float_t posIndex2;
};

struct absCmd_t
{
  int32_t time;
  int32_t cmd;
  int32_t cellWidth;
  int32_t cellLevel;
  int32_t cellDir;
  int32_t pulseWidth;
  int32_t transitionTime;
  float_t R;
};

struct relState_t
{
  int32_t inputCnt;

  int32_t prevCh0Level;
  int32_t prevCh1Level;

  int32_t tCnt;
  int32_t prevState;
  int32_t prevDir;
  int32_t prevPos;
  float_t prevPos2;

  relCmd_t prevCmd;
};

struct  absState_t
{
  relCmd_t cmdHistory[4];
  int32_t nHistory;
  int32_t nOut;

  int32_t firstTransition;

  int32_t prevState;
  int32_t prevDir;
  int32_t prevTime;
  int32_t prevPulseWidthTime;
  int32_t pulseWidth;
  int32_t command;

  int prevPosition0;  // without error correction
  int prevPosition1;  // with error correction
  int lockCnt;        // without error correction
  int upDateCnt;      // without error correction
  int errCnt;         // number of error correction

};



/// <summary>
/// THis struct is for C# program to pass in parameters
/// </summary>
struct config_t
{
  float adcKHz;
  int32_t hiResEnable;

  uint16_t  initLevelCh0_0;
  uint16_t  initLevelCh0_1;
  uint16_t  initLevelCh1_0;
  uint16_t  initLevelCh1_1;
  int16_t   Thresh_0_1;
  int16_t   Thresh_1_0;
  int32_t   errorCorrect;
  float     minMove_mm;
  uint32_t  Developer;
  int       newParam;
};

struct DataHeader
{
  float Spacing;
  uint16_t ADCFreqKHz;
  uint16_t Ch0ThreshL;
  uint16_t Ch0ThreshH;
  uint16_t Ch1ThreshL;
  uint16_t Ch1ThreshH;
};

//------------- Utility functions ----------------------//
//template <typename T> void clear_queue(std::queue<T>& q)
//{
//  std::queue<T> q_empty;
//  std::swap(q, q_empty);
//}

//////////////////  API /////////////////////

class semaphore
{
  std::mutex _mutex;
  std::condition_variable _condition;
  unsigned long _count = 0; 

public:
  void release()
  {
    std::lock_guard<decltype(_mutex)> lock(_mutex);
    ++_count;
    _condition.notify_one();
  }

  void acquire()
  {
    std::unique_lock<decltype(_mutex)> lock(_mutex);
    while (!_count)
      _condition.wait(lock);
    --_count;
  }

  bool try_acquire() {
    std::lock_guard<decltype(_mutex)> lock(_mutex);
    if (_count)
    {
      --_count;
      return true;
    }
    return false;
  }
};

//-------------------- Thread Safe, blocking queue --------------------------/
template <class T> class BlockingQueue
{
public:
  BlockingQueue()
  {
  }
  ~BlockingQueue()
  {
    clear();
  }

  void push(T item)
  {
    unique_lock<std::mutex> wlck(_mutex);
    _q.push_back(item);
    isEmpty.notify_all();
  }

  bool empty()
  {
    unique_lock<std::mutex> lck(_mutex);
    return _q.empty();
  }

  size_t size()
  {
    unique_lock<std::mutex> lck(_mutex);
    return _q.size();
  }

  bool pop(T& value, int ms = 100)
  {
    unique_lock<std::mutex> lck(_mutex);
    while (_q.empty()) {
      isEmpty.wait_for(lck, std::chrono::milliseconds(ms));
      return false;
    }
    value = _q.front();
    _q.pop_front();
    return true;
  }
  void pop_front()
  {
    if (!empty())
      _q.pop_front();
  }
  bool front(T& value)
  {
    unique_lock<std::mutex> lck(_mutex);
    while (_q.empty()) {
      //isEmpty.wait_for(lck, std::chrono::milliseconds(10));
      isEmpty.wait(lck);
      return false;
    }
    value = _q.front();
    return true;
  }
  T back()
  {
    unique_lock<std::mutex> lck(_mutex);
    while (_q.empty()) {
      isEmpty.wait(lck);
    }
    T value = _q.back();
    return value;
  }

  T front()
  {
    unique_lock<std::mutex> lck(_mutex);
    while (_q.empty()) {
      //isEmpty.wait_for(lck, std::chrono::milliseconds(10));
      isEmpty.wait(lck);
    }
    T value = _q.front();
    return value;
  }
  void clear()
  {
    unique_lock<std::mutex> wlck(_mutex);
    _q.clear();
  }
private:
  std::mutex _mutex;
  condition_variable isEmpty;
  std::deque<T> _q;  // use dequeue directly
};

#define SAFE_DELETE_OBJ(_pObj)  {\
  if (nullptr != (_pObj)) delete (_pObj); \
  (_pObj) = nullptr; \
}

#define SAFE_DELETE_ARRAY(_pArr)  {\
  if (nullptr != (_pArr)) delete [](_pArr); \
  (_pArr) = nullptr; \
}