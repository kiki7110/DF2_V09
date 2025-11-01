#pragma once
#include <stdint.h>

struct sensorQueueStatus_t
{
  int32_t count;
  int32_t state;   // 0=empty, 1=partial, 2=full
  char pattern[MAX_MATCH_SIZE] ;
  uint64_t value;

  int32_t kcmd;
  int32_t err[2];
  int32_t cmd;
  int32_t position;
  int32_t valid;
  int32_t retry;

};

struct  sensorQueue_t
{
  int32_t data[MAX_MATCH_SIZE] ;
  int32_t head;
  int32_t tail;
  int32_t current;
  int32_t size;
  sensorQueueStatus_t status;

  sensorQueue_t():  head(0), tail(0), current(-1), size(0)
  {
    for (int k = 0; k < MAX_MATCH_SIZE; k++)
    {
      data[k] = -2147483648;   // circular queue
    }
  }
  sensorQueue_t(const sensorQueue_t& src)
  {
    *this = src; // 
  }
  //sensorQueue_t& operator=(const sensorQueue_t& src)
  //{
  //  return *this = src;
  //}

  void Init(int nmatch);
  sensorQueueStatus_t Status();
  int Insert(int bitValue, int direction, int flushOnErr);
  sensorQueueStatus_t Position(uint64_t* codeOut, int nCode, int k, int err, int cmd);
  int CurrentPosition(uint64_t* codeOut, int nCode);
};

