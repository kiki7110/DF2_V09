#include <thread>
#include <mutex>
#include <queue>
#include <string>
#include <condition_variable>
#include <chrono>

#include "utility.h"
#include "SensorQueue.h"

void sensorQueue_t::Init(int nmatch)
{
  for (int k = 0; k < nmatch + 1; k++) 
  {
    data[k] = -2147483648;   // circular queue
  }
  head = 0;                   // point to next available (1 more than last valid), 0-based
  tail = 0;                   // point to first valid, 0-based
  current = -1;               // point to last update, 0-based
  size = nmatch + 1;
}
sensorQueueStatus_t sensorQueue_t::Status()
{
  sensorQueueStatus_t status;

  status.count = (head - tail + size) % size;
  status.state = 1; // 'partial'
  status.state = (status.count == 0) ? 0 : status.state;          // empty
  status.state = (status.count == (size - 1)) ? 2 : status.state;  // full

  status.value = 0;
  uint64_t weight = 1;
  for (int k = 0; k < status.count; k++) {
    int index = tail + k;
    index = index % size;
    status.pattern[k] = char(data[index] + int('0'));    // 0,1,2,3
    status.value += weight * data[index];
    weight *= 4;
  }

  return (status);
}

int sensorQueue_t::Insert(int bitValue, int direction, int flushOnErr)
{
  sensorQueueStatus_t status = Status();

  int err = 0;

  switch (status.state) {
  case 0: // empty
    if (direction == 1) {                   // insert
      current = tail;
      data[current] = bitValue;
      head = (head + 1) % size;
    }
    else if (direction == -1) {           // insert
      tail = (tail - 1 + size) % size;
      current = tail;
      data[current] = bitValue;
    }
    break;
  case 2: // full
    if ((current == tail) && (direction == -1)) {                        // insert
      tail = (tail - 1 + size) % size;
      current = tail;
      data[current] = bitValue;
      head = (head - 1 + size) % size;
    }
    else if ((current == ((head - 1 + size) % size)) && (direction == 1)) {    // insert
      current = head;
      data[current] = bitValue;
      tail = (tail + 1) % size;
      head = (head + 1) % size;
    }
    else if (direction == -1) {                                               // overwrite
      current = (current - 1 + size) % size;
      int olddata = data[current];
      err = olddata != bitValue;
      data[current] = bitValue;
    }
    else if (direction == 1) {                                                    // overwrite
      current = (current + 1) % size;
      int olddata = data[current];
      err = olddata != bitValue;
      data[current] = bitValue;
    }
    break;
  case 1: // 'partial'
    if ((current == tail) && (direction == -1)) {                       // insert
      tail = (tail - 1 + size) % size;
      current = tail;
      data[current] = bitValue;
    }
    else if ((current == ((head - 1 + size) % size)) && (direction == 1)) {  // insert
      current = head;
      data[current] = bitValue;
      head = (head + 1) % size;
    }
    else if (direction == -1) {                                           // overwrite
      current = (current - 1 + size) % size;
      int olddata = data[current];
      err = olddata != bitValue;
      data[current] = bitValue;
    }
    else if (direction == 1) {                                            // overwrite
      current = (current + 1) % size;
      int olddata = data[current];
      err = olddata != bitValue;
      data[current] = bitValue;
    }
    break;
  default:
    break;
  }

  if (err & flushOnErr) {
    Init(size - 1);
  }

  return (err);
}

sensorQueueStatus_t sensorQueue_t::Position(uint64_t* codeOut, int nCode, int k, int err, int cmd)
{
  sensorQueueStatus_t status = Status();

  status.kcmd = k;
  status.err[0] = err;
  status.cmd = cmd;    // command{k};
  if (status.count == size - 1) {

    int index = -1;
    for (int m = 0; m < nCode; m++) {
      if (status.value == codeOut[m]) {
        index = m;
        break;
      }
    }

    int isempty = (index == -1);

    status.position = isempty ? -1 : index + ((current - tail + size) % size);
    status.err[1] = isempty;    // empty
    status.valid = (!isempty) && (err == 0);
    status.retry = isempty | (err == 1);
  }
  else {
    status.position = -1;
    status.err[1] = 0;
    status.valid = 0;
    status.retry = 0;
  }
  return (status);
}

int  sensorQueue_t::CurrentPosition(uint64_t* codeOut, int nCode)
{
  sensorQueueStatus_t status = Status();

  int positionOut = 0;
  if (status.count == size - 1) {

    if (status.value == codeOut[nCode - 1]) {
      positionOut = 2;
    }

    if (status.value == codeOut[nCode - 2]) {
      positionOut = 1;
    }

    if (status.value == codeOut[0]) {
      positionOut = -2;
    }

    if (status.value == codeOut[1]) {
      positionOut = -1;
    }
  }
  return(positionOut);
}


