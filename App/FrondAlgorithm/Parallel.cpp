#include "Process.h"
#include <optional>
#include <iostream>
using namespace std;

#if MULTITHREAD
typedef void(__stdcall* LocationCallback)(float2_t newLoc);

static LocationCallback _pfn = nullptr;
static float _minMove = 0;
static bool s_bInitialized = false;
static std::string _baseFolder;
std::thread _thread;

////////////////////////////////////////////////////////////
param_t     g_param;
relState_t  g_relState;
absState_t  g_absState;

Queue<short2_t> adcQueue;
Queue<relCmd_t> relCmdQueue;
Queue<absCmd_t> absCmdQueue;
std::queue<float2_t> outRelativeQueue;
std::queue<float2_t> outAbsoluteQueue;

sensorQueue_t sensorQueue;
float2_t* p_barcode1 = nullptr;
float2_t* p_barcode2 = nullptr;
uint32_t* p_codeOut = nullptr;

const int stateTable[4][4] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };

//------ XLin --------------------->
// output dump
FILE* fpRelOut = nullptr, * fpAbsOut = nullptr;

#define SAFE_DELETE(_p)   \
 if (nullptr != (_p)) { \
   delete [](_p); \
    (_p) = nullptr;\
 }

std::atomic_bool g_bContinue = true;

std::atomic_uint32_t process_cnt = 0;
semaphore semThread2, semThread3, semThread4;
std::thread thds[4];

void sensorQueueInit(int nmatch, sensorQueue_t * Q)
{
  for (int k = 0; k < nmatch + 1; k++) {
    Q->data[k] = -2147483648;   // circular queue
  };
  Q->head = 0;                   // point to next available (1 more than last valid), 0-based
  Q->tail = 0;                   // point to first valid, 0-based
  Q->current = -1;               // point to last update, 0-based
  Q->size = nmatch + 1;
}

sensorQueueStatus_t sensorQueueStatus(sensorQueue_t * Q)
{
  sensorQueueStatus_t status;

  status.count = (Q->head - Q->tail + Q->size) % Q->size;
  status.state = 1; // 'partial'
  status.state = (status.count == 0) ? 0 : status.state;          // empty
  status.state = (status.count == (Q->size - 1)) ? 2 : status.state;  // full

  status.value = 0;
  int weight = 1;
  for (int k = 0; k < status.count; k++) {
    int index = Q->tail + k;
    index = index % Q->size;
    status.pattern[k] = char(Q->data[index] + int('0'));    // 0,1,2,3
    status.value += weight * Q->data[index];
    weight *= 4;
  }

  return(status);
}

sensorQueue_t sensorQueueCopy(sensorQueue_t * Q)
{
  sensorQueue_t Qout = *Q;
  return(Qout);
}

int sensorQueueInsert(sensorQueue_t * Q, int bitValue, int direction, int flushOnErr)
{
  sensorQueueStatus_t status = sensorQueueStatus(Q);

  int err = 0;

  switch (status.state) {
  case 0: // empty
    if (direction == 1) {                   // insert
      Q->current = Q->tail;
      Q->data[Q->current] = bitValue;
      Q->head = (Q->head + 1) % Q->size;
    }
    else if (direction == -1) {           // insert
      Q->tail = (Q->tail - 1 + Q->size) % Q->size;
      Q->current = Q->tail;
      Q->data[Q->current] = bitValue;
    }
    break;
  case 2: // full
    if ((Q->current == Q->tail) & (direction == -1)) {                        // insert
      Q->tail = (Q->tail - 1 + Q->size) % Q->size;
      Q->current = Q->tail;
      Q->data[Q->current] = bitValue;
      Q->head = (Q->head - 1 + Q->size) % Q->size;
    }
    else if ((Q->current == ((Q->head - 1 + Q->size) % Q->size)) & (direction == 1)) {    // insert
      Q->current = Q->head;
      Q->data[Q->current] = bitValue;
      Q->tail = (Q->tail + 1) % Q->size;
      Q->head = (Q->head + 1) % Q->size;
    }
    else if (direction == -1) {                                               // overwrite
      Q->current = (Q->current - 1 + Q->size) % Q->size;
      int olddata = Q->data[Q->current];
      err = olddata != bitValue;
      Q->data[Q->current] = bitValue;
    }
    else if (direction == 1) {                                                    // overwrite
      Q->current = (Q->current + 1) % Q->size;
      int olddata = Q->data[Q->current];
      err = olddata != bitValue;
      Q->data[Q->current] = bitValue;
    }
    break;
  case 1: // 'partial'
    if ((Q->current == Q->tail) & (direction == -1)) {                       // insert
      Q->tail = (Q->tail - 1 + Q->size) % Q->size;
      Q->current = Q->tail;
      Q->data[Q->current] = bitValue;
    }
    else if ((Q->current == ((Q->head - 1 + Q->size) % Q->size)) & (direction == 1)) {  // insert
      Q->current = Q->head;
      Q->data[Q->current] = bitValue;
      Q->head = (Q->head + 1) % Q->size;
    }
    else if (direction == -1) {                                           // overwrite
      Q->current = (Q->current - 1 + Q->size) % Q->size;
      int olddata = Q->data[Q->current];
      err = olddata != bitValue;
      Q->data[Q->current] = bitValue;
    }
    else if (direction == 1) {                                            // overwrite
      Q->current = (Q->current + 1) % Q->size;
      int olddata = Q->data[Q->current];
      err = olddata != bitValue;
      Q->data[Q->current] = bitValue;
    }
    break;
  default:
    break;
  }

  if (err & flushOnErr) {
    sensorQueueInit(Q->size - 1, Q);
  }

  return(err);
}

sensorQueueStatus_t sensorQueuePosition(sensorQueue_t * Q, unsigned int* codeOut, int nCode, int k, int err, int cmd)
{
  sensorQueueStatus_t status = sensorQueueStatus(Q);

  status.kcmd = k;
  status.err[0] = err;
  status.cmd = cmd;    // command{k};
  if (status.count == Q->size - 1) {

    int index = -1;
    for (int m = 0; m < nCode; m++) {
      if (status.value == codeOut[m]) {
        index = m;
        break;
      }
    }

    int isempty = (index == -1);

    status.position = isempty ? -1 : index + ((Q->current - Q->tail + Q->size) % Q->size);
    status.err[1] = isempty;    // empty
    status.valid = (!isempty) & (err == 0);
    status.retry = isempty | (err == 1);
  }
  else {
    status.position = -1;
    status.err[1] = 0;
    status.valid = 0;
    status.retry = 0;
  }
  return(status);
}


void process1()
{
  Queue<short2_t>* p_adcQueue = &adcQueue;
  Queue<relCmd_t>* p_cmdQueue = &relCmdQueue;
  param_t* p_param = &g_param;
  relState_t* p_state = &g_relState;
  relCmd_t cmd;

  short2_t xn;
  
  while (g_bContinue)
  {
    if (!p_adcQueue->pop(xn))
      continue;

    // hysteresis
    int xthres = (p_state->prevCh0Level == 0) ? p_param->adcThreshold_0_1 : p_param->adcThreshold_1_0;
    int xch0 = (xn.x > xthres);
    xthres = (p_state->prevCh1Level == 0) ? p_param->adcThreshold_0_1 : p_param->adcThreshold_1_0;
    int xch1 = (xn.y > xthres);

    int newState = 2 * xch0 + xch1; // 0-3

    p_state->prevState = (p_state->prevState < 0) ? newState : p_state->prevState;

    int stateIndex = stateTable[p_state->prevState][newState];

    int newDir = p_state->prevDir;
    int tCnt = p_state->tCnt;
    int cntInc = 0;
    float cntInc2 = 0;

    switch (stateIndex) {
    case 1:
    case 6:
    case 11:
    case 16:    // (newState == prevState)
      newDir = p_state->prevDir;
      cntInc = 0;
      cntInc2 = 0;
      break;
    case 3:     // (prevState == 0) & (newState == 2)
      newDir = 1;
      cntInc = 0;
      cntInc2 = 0.5;
      break;
    case 9:     // (prevState == 2) & (newState == 0)
      newDir = -1;
      cntInc = -1 * (p_state->prevDir == -1);
      cntInc2 = -0.5;
      break;
    case 12:    // (prevState == 2) & (newState == 3)
      newDir = 1;
      cntInc = 1 * (p_state->prevDir == 1);
      cntInc2 = 0.5;
      break;
    case 15:    // (prevState == 3) & (newState == 2)
      newDir = -1;
      cntInc = 0;
      cntInc2 = -0.5;
      break;
    case 2:     // (prevState == 0) & (newState == 1)
      newDir = -1;
      cntInc = 0;
      cntInc2 = -0.5;
      break;
    case 5:     // (prevState == 1) & (newState == 0)
      newDir = 1;
      cntInc = 1 * (p_state->prevDir == 1);
      cntInc2 = 0.5;
      break;
    case 8:     // (prevState == 1) & (newState == 3)
      newDir = -1;
      cntInc = -1 * (p_state->prevDir == -1);
      cntInc2 = -0.5;
      break;
    case 14:    // (prevState == 3) & (newState == 1)
      newDir = 1;
      cntInc = 0;
      cntInc2 = 0.5;
      break;
    default:
      printf("%d illegal state\n", p_state->inputCnt);
      newDir = 0;
      cntInc = 0;
      cntInc2 = 0;
      break;
    }

    tCnt = (p_state->prevState != newState) ? 1 : tCnt + 1;

    cmd.timeCnt = p_state->inputCnt + 1;
    cmd.state = newState;
    cmd.dir = newDir;
    cmd.cntInc = cntInc;
    cmd.tCnt = tCnt;
    cmd.cntInc2 = cntInc2;

    if (!p_cmdQueue->empty()) {
      cmd.posIndex = p_cmdQueue->back().posIndex + cntInc;
      cmd.posIndex2 = p_cmdQueue->back().posIndex2 + cntInc2;
    }
    else {
      cmd.posIndex = cntInc;
      cmd.posIndex2 = cntInc2;
    }

    //p_state->prevCmd = p_cmdQueue->front();

    p_cmdQueue->push(cmd);

    p_state->prevState = newState;
    p_state->prevDir = newDir;
    p_state->inputCnt += 1;
    p_state->tCnt = tCnt;
    semThread2.release();
  }
}


void process2(int popEnable)
{
  Queue<relCmd_t>* p_cmdQueue = &relCmdQueue;
  param_t* p_param = &g_param;
  relState_t* p_state = &g_relState;
  std::queue<float2_t>* p_relOutQueue = &outRelativeQueue;
  relCmd_t cmd;

  while (g_bContinue)
  {
    semThread2.acquire();

    relCmd_t cmd = p_cmdQueue->front();
    if ((p_cmdQueue->size() > 1) & (popEnable == 1)) { // leave 1 entry to accumulate over
      p_cmdQueue->pop();
    }

    float dt_ms = 1.0f / p_param->adcFs_KHz;

    float2_t xout;

    if (p_param->hiResEnable == 1) {
      int index = 2 * cmd.posIndex2;
      index = (index < 0) ? 0 : index;
      index = (index >= p_param->nBarcode2) ? p_param->nBarcode2 - 1 : index;
      xout.x = p_barcode2[index].x;       // mm
    }
    else {
      int index = cmd.posIndex;
      index = (index < 0) ? 0 : index;
      index = (index >= p_param->nBarcode1) ? p_param->nBarcode1 - 1 : index;
      xout.x = p_barcode1[index].x;       // mm
    }

    xout.y = cmd.timeCnt * dt_ms;       // ms

    fwrite(&xout, sizeof(float2_t), 1, fpRelOut);
    //fflush(fpRelOut);

    p_relOutQueue->push(xout);
    semThread3.release();
  }
}

void
process3(int popEnable)
{
  Queue<relCmd_t>* p_relCmdQueue = &relCmdQueue;
  Queue<absCmd_t>* p_absCmdQueue = &absCmdQueue;
  param_t* p_param = &g_param;
  relState_t* p_relState = &g_relState;
  absState_t* p_absState = &g_absState;
  relCmd_t relCmd;
  absCmd_t absCmd;

  while (g_bContinue)
  {
    semThread3.acquire();

    relCmd = p_relCmdQueue->front();

    if ((p_relCmdQueue->size() > 1) & (popEnable == 1)) { // leave 1 entry to accumulate over
      p_relCmdQueue->pop();
    }

    if (relCmd.state != p_absState->prevState) {

      p_absState->firstTransition = (p_absState->firstTransition < 0 & p_absState->prevState >= 0) ? relCmd.timeCnt - 1 : p_absState->firstTransition;

      relCmd_t prevCmd = p_relState->prevCmd;

      if (p_absState->nHistory <= 3) {
        p_absState->cmdHistory[p_absState->nHistory] = prevCmd; // low index is oldest
        p_absState->nHistory += 1;
      }
      else {
        p_absState->cmdHistory[0] = p_absState->cmdHistory[1];
        p_absState->cmdHistory[1] = p_absState->cmdHistory[2];
        p_absState->cmdHistory[2] = p_absState->cmdHistory[3];
        p_absState->cmdHistory[3] = prevCmd;
        p_absState->nHistory = 4;
      }

      if (relCmd.cntInc != 0) {
        p_absState->pulseWidth = relCmd.timeCnt - p_absState->prevPulseWidthTime - (p_absState->nOut == 0); // width measured in time
        p_absState->prevPulseWidthTime = relCmd.timeCnt;
      }

      if (p_absState->nHistory == 4) {

        int mask = (((p_absState->cmdHistory[1].state == 0) & (p_absState->cmdHistory[2].state == 2) & (p_absState->cmdHistory[3].state == 3)) |
          ((p_absState->cmdHistory[1].state == 3) & (p_absState->cmdHistory[2].state == 1) & (p_absState->cmdHistory[3].state == 0)) |
          ((p_absState->cmdHistory[1].state == 0) & (p_absState->cmdHistory[2].state == 1) & (p_absState->cmdHistory[3].state == 3)) |
          ((p_absState->cmdHistory[1].state == 3) & (p_absState->cmdHistory[2].state == 2) & (p_absState->cmdHistory[3].state == 0)));

        if (mask) {

          int transitionTime = p_absState->cmdHistory[2].tCnt * p_absState->cmdHistory[2].dir;
          int transitionDir = p_absState->cmdHistory[2].dir;

          float R = ((float)p_absState->pulseWidth) / ((float)transitionTime);
          int cellWidth = 1 + (fabs(R) > p_param->ratioThres);

          int time = p_absState->cmdHistory[0].timeCnt;//absState->prevTime; //absState->cmdHistory[0].time; // should be -1 ?

          if (p_absState->nOut == 0) {
            time = p_absState->firstTransition;
            cellWidth = 1;
          }

          p_absState->prevTime = time; //absState->cmdHistory[0].timeCnt;

          int cellLevel = (p_absState->cmdHistory[1].state == 3);
          int cellDir = p_absState->prevDir;
          p_absState->prevDir = transitionDir;

          // [1,2,3,4]: bit0_fwd1 bit1_fwd1 bit0_fwd2 bit1_fwd2, [-1,-2,-3,-4]: bit0_bwd1 bit1_bwd1 bit0_bwd2 bit1_bwd2

          p_absState->command = cellDir * (cellLevel + 1 + 2 * (cellWidth - 1));

          absCmd.cmd = p_absState->command;
          absCmd.time = time;
          absCmd.cellWidth = cellWidth;
          absCmd.cellLevel = cellLevel;
          absCmd.cellDir = cellDir;
          absCmd.pulseWidth = p_absState->pulseWidth;
          absCmd.transitionTime = transitionTime;
          absCmd.R = R;

          p_absCmdQueue->push(absCmd);

          p_absState->nOut += 1;

        }
      }

      p_absState->prevState = relCmd.state;
    }

    p_relState->prevCmd = relCmd;
    semThread4.release();
    process_cnt++;
  }
  //     float dt_ms = 1.0f / param->adcFs_KHz;
  // 
  //     float2_t xout;
  // 
  //     if (param->hiResEnable == 1) {
  //         int index = 2 * relCmd.posIndex2;
  //         index = (index < 0) ? 0 : index;
  //         index = (index >= param->nBarcode2) ? param->nBarcode2 - 1 : index;
  //         xout.x = p_barcode2[index].x;       // mm
  //     } else {
  //         int index = relCmd.posIndex;
  //         index = (index < 0) ? 0 : index;
  //         index = (index >= param->nBarcode1) ? param->nBarcode1 - 1 : index;
  //         xout.x = p_barcode1[index].x;       // mm
  //     }
  // 
  //     xout.y = relCmd.timeCnt * dt_ms;       // ms
  // 
  //     outQueue->push(xout);

}


void process4(int popEnable)
{
  static float lastPos = -1;

  Queue<absCmd_t>* p_absCmdQueue = &absCmdQueue;
  sensorQueue_t* Q = &sensorQueue;
  std::queue<float2_t>* p_absOutQueue = &outAbsoluteQueue;
  param_t* p_param = &g_param;
  absState_t* p_absState = &g_absState;

  int flushOnErr = 0;
  absCmd_t absCmd;

  while (g_bContinue)
  {
    semThread4.acquire();

    absCmd = p_absCmdQueue->front();

    if (popEnable == 1) { // leave 1 entry to accumulate over
      p_absCmdQueue->pop();
    }

    sensorQueue_t prevQ = *Q;
    sensorQueue_t* Qprev = &prevQ;

    int err = 0;
    switch (absCmd.cmd) {
    case 1: // % forward 0 bit , 1 width 0
      err = sensorQueueInsert(Q, 0, 1, flushOnErr);
      break;
    case 2: // forward 1 bit , 1 width 1
      err = sensorQueueInsert(Q, 1, 1, flushOnErr);
      break;
    case 3: // forward 0 bit , 2 width, 2
      err = sensorQueueInsert(Q, 2, 1, flushOnErr);
      break;
    case 4: // forward 1 bit , 2 width, 3
      err = sensorQueueInsert(Q, 3, 1, flushOnErr);
      break;
    case -1: // backward 0 bit , 1 width
      err = sensorQueueInsert(Q, 0, -1, flushOnErr);
      break;
    case -2: // backward 1 bit , 1 width
      err = sensorQueueInsert(Q, 1, -1, flushOnErr);
      break;
    case -3: // backward 0 bit , 2 width
      err = sensorQueueInsert(Q, 2, -1, flushOnErr);
      break;
    case -4: // backward 1 bit , 2 width
      err = sensorQueueInsert(Q, 3, -1, flushOnErr);
      break;
    case 0:
      break;
    default:
      break;
    }

    sensorQueueStatus_t status = sensorQueuePosition(Q, p_codeOut, p_param->nCodeOut, p_absState->nOut, err, absCmd.cmd);

    if (p_param->errorCorrect & (status.valid == 0) & (status.state == 2)) {
      err = 1;
      int newcommand = 0;
      switch (absCmd.cmd) {
      case 1: // forward 0 bit , 1 width
        newcommand = 3;
        break;
      case 2: //  forward 1 bit , 1 width 
        newcommand = 4;
        break;
      case 3: //  forward 0 bit , 2 width, 
        newcommand = 1;
        break;
      case 4: //  forward 1 bit , 2 width, 
        newcommand = 2;
        break;
      case -1: //  backward 0 bit , 1 width
        newcommand = -3;
        break;
      case -2: //  backward 1 bit , 1 width
        newcommand = -4;
        break;
      case -3: //  backward 0 bit , 2 width
        newcommand = -1;
        break;
      case -4: //  backward 1 bit , 2 width
        newcommand = -2;
        break;
      default:
        break;
      }

      int newbitValue = (newcommand >= 0) ? newcommand : -newcommand;
      newbitValue -= 1;
      int newdirection = (newcommand >= 0) ? 1 : -1;
      newdirection = (newcommand == 0) ? 0 : newdirection;

      int newerr = sensorQueueInsert(Qprev, newbitValue, newdirection, flushOnErr);

      sensorQueueStatus_t newstatus = sensorQueuePosition(Qprev, p_codeOut, p_param->nCodeOut, p_absState->nOut, newerr, newcommand);

      if (newstatus.valid == 1) {
        *Q = *Qprev;
        status = newstatus;
        err = newerr;
      }
    }

    if (status.position >= 0) {

      if (status.valid) {

        float2_t xout;

        int index = status.position;
        index = (index < 0) ? 0 : index;
        index = (index >= p_param->nBarcode1) ? p_param->nBarcode1 - 1 : index;
        xout.x = p_barcode1[index].x;       // mm
        xout.y = absCmd.time / p_param->adcFs_KHz;                   // time_ms

        fwrite(&xout, sizeof(float2_t), 1, fpAbsOut);
        //fflush(fpAbsOut);

        if ((nullptr != _pfn) && (fabs(xout.x - lastPos) > _minMove))
          (*_pfn)(xout);
        //p_absOutQueue->push(xout);
      }
    }
  }
}



//////////////////////////////////////////////////////////////////////////////////
// Interface functions

// this is used for processing continuous stream of packet
extern "C" FRONDAPI void OnPacketData(short2_t * buf, int32_t nPairs)
{
  for (int i = 0; i < nPairs; i++)
  {
    adcQueue.push(buf[i]);
  }
}

// 'buf' is interleaved array of 2 channels. 
extern "C" FRONDAPI int64_t OnAdcData(short2_t * buf, int32_t nPairs)
{
  process_cnt = 0;
  std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
  for (int i = 0; i < nPairs; i++)
  {
    adcQueue.push(buf[i]);
  }

  // somehow this blocks thread 4
  while (process_cnt < nPairs)
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

  std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();
  return std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count() ;

}
extern "C" FRONDAPI void ResetState()
{
  Cleanup(); // kills everything

  g_relState.inputCnt = 0;
  g_relState.prevCh0Level = 0;
  g_relState.prevCh1Level = 0;

  g_relState.tCnt = 0;
  g_relState.prevState = -1; // not defined
  g_relState.prevDir = 0;    // not defined
  g_relState.prevPos = 0;
  g_relState.prevPos2 = 0;

  g_absState.nHistory = 0;
  g_absState.prevState = -1;
  g_absState.prevDir = 1;
  g_absState.prevTime = 0;
  g_absState.prevPulseWidthTime = 0;
  g_absState.pulseWidth = 0;
  g_absState.nOut = 0;
  g_absState.firstTransition = -1;

  sensorQueueInit(g_param.nmatch, &sensorQueue);
  process_cnt = 0;
  thds[0] = std::thread(process1);
  thds[1] = std::thread(process2, 0);
  thds[2] = std::thread(process3, 1);
  thds[3] = std::thread(process4, 1);
  s_bInitialized = true;

}
extern "C" FRONDAPI void ChangeThresholds(int16_t T_0_1, int16_t T_1_0)
{
  g_param.adcThreshold_0_1 = T_0_1;
  g_param.adcThreshold_1_0 = T_1_0;
}

extern "C" FRONDAPI void InitAlgorithm(const char* folder, float fMinMove, LocationCallback pfn)
{
  std::string filename;
  int nData;
  long nFileSize;

  if (s_bInitialized)
  {
    ResetState();
    return;
  }
  _minMove = fMinMove;
  _pfn = pfn;
  _baseFolder = folder;

  //filename.assign("e:\\al\\alg3\\param.bin");
  filename = _baseFolder + "param.bin";
  nFileSize = getFileSize(filename.c_str());
  nData = nFileSize / sizeof(int);
  readBinInt(filename.c_str(), (unsigned int*)&g_param, nData);

  filename = _baseFolder + "barcode1.bin";
  //filename.assign("e:\\al\\alg3\\barcode1.bin");
  nFileSize = getFileSize(filename.c_str());
  nData = nFileSize / sizeof(float);
  p_barcode1 = (float2_t*)malloc(nFileSize);
  readBinFloat(filename.c_str(), (float*)p_barcode1, nData);

  //filename.assign("e:\\al\\alg3\\barcode2.bin");
  filename = _baseFolder + "barcode2.bin";
  nFileSize = getFileSize(filename.c_str());
  nData = nFileSize / sizeof(float);
  p_barcode2 = (float2_t*)malloc(nFileSize);
  readBinFloat(filename.c_str(), (float*)p_barcode2, nData);

  //filename.assign("e:\\al\\alg3\\codeOut.bin");
  filename = _baseFolder + "codeOut.bin";
  nData = nFileSize / sizeof(unsigned int);
  p_codeOut = (unsigned int*)malloc(nFileSize);
  readBinInt(filename.c_str(), (unsigned int*)p_codeOut, nData);

  dumpParam(&g_param);
  // XLin --->
  filename = _baseFolder + "Data\\relPostimeOut_xi.bin";
  fpRelOut = fopen(filename.c_str(), "wb");

  filename = _baseFolder + "Data\\absPostimeOut_xi.bin";
  fpAbsOut = fopen(filename.c_str(), "wb");
  //< --- XLin

    // initialize state
  relState_t* p_relState = &g_relState;
  absState_t* p_absState = &g_absState;

  g_relState.inputCnt = 0;
  g_relState.prevCh0Level = 0;
  g_relState.prevCh1Level = 0;

  g_relState.tCnt = 0;
  g_relState.prevState = -1; // not defined
  g_relState.prevDir = 0;    // not defined
  g_relState.prevPos = 0;
  g_relState.prevPos2 = 0;

  g_absState.nHistory = 0;
  g_absState.prevState = -1;
  g_absState.prevDir = 1;
  g_absState.prevTime = 0;
  g_absState.prevPulseWidthTime = 0;
  g_absState.pulseWidth = 0;
  g_absState.nOut = 0;
  g_absState.firstTransition = -1;

  sensorQueueInit(g_param.nmatch, &sensorQueue);

  thds[0] = std::thread(process1);
  thds[1] = std::thread(process2, 0);
  thds[2] = std::thread(process3, 1);
  thds[3] = std::thread(process4,1);
  s_bInitialized = true;

}

void Cleanup()
{
  if (s_bInitialized)
  {
    short2_t x;
    relCmd_t relCmd;
    absCmd_t absCmd;

    std::thread::id no_thread;

    x.x = x.y = 0;
    memset(&relCmd, 0, sizeof(relCmd));
    memset(&absCmd, 0, sizeof(absCmd));

    // set exit flag
    g_bContinue = false;

    // wake up threads
    adcQueue.push(x);

    relCmdQueue.push(relCmd);
    semThread2.release();
    relCmdQueue.push(relCmd);
    semThread3.release();
    absCmdQueue.push(absCmd);
    semThread4.release();

    for (int i = 0; i < 4; i++)
    {
      if (no_thread != thds[i].get_id())
        thds[i].join();
    }
    fflush(fpAbsOut);
    fflush(fpRelOut);

    SAFE_DELETE(p_barcode1);
    SAFE_DELETE(p_barcode2);
    SAFE_DELETE(p_codeOut);

    fclose(fpAbsOut);
    fclose(fpRelOut);
    s_bInitialized = false;
  }
}
#endif