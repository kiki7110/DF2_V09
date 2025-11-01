#include "stm32h7xx_hal.h"
#include "cmsis_os2.h"
#include "Detect.h"

extern Signal<short2_t> sigClean;
//extern const param_t c_param;
//extern float2_t barcode1[]; //519] = {
//extern float2_t barcode2[]; //1037] = {
//extern uint32_t codeSeq[]; //519] = {
//extern uint64_t codeOut[]; //502] = {

const float fMinMove = 0.1f;

const int stateTable[4][4] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };

cDetect::cDetect():
  _process_cnt(0),
	_abs_cnt(0),
	_rel_cnt(0),
	_last_tick(0),
  _continue(true),
  _bInitialized(false),
  _cfg(),
  _param(),
  _relState(),
  _absState(),
  _clipQueue(0),
  _relCmdQueue(),
//  _absCmdQueue(),
  _sensorQueue0(),
  _sensorQueue1(),
  _pBarcode1(nullptr),
  _pBarcode2(nullptr),
  _pCodeOut(nullptr),
  _pCodeSequence(nullptr),
  _relPos(), _absPos(),
	_slot(this, &cDetect::AddCleanedSample),
  _thd(nullptr)
{
}

cDetect::~cDetect()
{
  if (_bInitialized)
  {
    _continue = false; // set flag
		
    osThreadTerminate(_thd);

    clearQueues();

    vPortFree(_pBarcode1);
    vPortFree(_pBarcode2);
    vPortFree(_pCodeOut);
		vPortFree(_pCodeSequence);
  }
  _bInitialized = false;
}

void cDetect::Init()
{

  if (_bInitialized)
  {
    Reset();
    return;
  }
	loadParameters();
	
	_clipQueue = osMessageQueueNew(QUEUE_DEPTH, sizeof(short2_t), NULL);
	sigClean.Connect(_slot);
	
  _thd = osThreadNew(cDetect::Process, this, NULL);

  _bInitialized = true;
}

void cDetect::loadParameters()
{
	readStruct<param_t>("param.bin", &_param);
	
	_pBarcode1 = readArray<float2_t>("barcode1.bin");
	_pBarcode2 = readArray<float2_t>("barcode2.bin");
	_pCodeOut = readArray<uint64_t>("codeOut.bin");
	_pCodeSequence = readArray<uint32_t>("codeSequence.bin");
	
	_relState.inputCnt = 0;
  _relState.prevCh0Level = 0;
  _relState.prevCh1Level = 0;

  _relState.tCnt = 0;
  _relState.prevState = -1; // not defined
  _relState.prevDir = 0;    // not defined
  _relState.prevPos = 0;
  _relState.prevPos2 = 0;

  _absState.nHistory = 0;
  _absState.prevState = -1;
  _absState.prevDir = 1;
  _absState.prevTime = 0;
  _absState.prevPulseWidthTime = 0;
  _absState.pulseWidth = 0;
  _absState.nOut = 0;
  _absState.firstTransition = -1;

  _absState.prevPosition0 = 0;  // without error correction
  _absState.prevPosition1 = 0;  // with error correction
  _absState.lockCnt = 0;
  _absState.upDateCnt = 0;
  _absState.errCnt = 0;


  _sensorQueue0.Init(_param.nmatch);
  _sensorQueue1.Init(_param.nmatch);

  _relPos.x = _relPos.y = _absPos.x = _absPos.y = 0;
  _process_cnt = 0;

}

void cDetect::clearQueues()
{
  osMessageQueueReset(_clipQueue);
  _relCmdQueue.clear();
//  _absCmdQueue.clear();
}

void cDetect::Reset()
{
  clearQueues();

  _relState.inputCnt = 0;
  _relState.prevCh0Level = 0;
  _relState.prevCh1Level = 0;

  _relState.tCnt = 0;
  _relState.prevState = -1; // not defined
  _relState.prevDir = 0;    // not defined
  _relState.prevPos = 0;
  _relState.prevPos2 = 0;

  _absState.nHistory = 0;
  _absState.prevState = -1;
  _absState.prevDir = 1;
  _absState.prevTime = 0;
  _absState.prevPulseWidthTime = 0;
  _absState.pulseWidth = 0;
  _absState.nOut = 0;
  _absState.firstTransition = -1;

  _absState.prevPosition0 = 0;  // without error correction
  _absState.prevPosition1 = 0;  // with error correction
  _absState.lockCnt = 0;
  _absState.upDateCnt = 0;
  _absState.errCnt = 0;

  _sensorQueue0.Init(_param.nmatch);
  _sensorQueue1.Init(_param.nmatch);

  _relPos.x = _relPos.y = _absPos.x = _absPos.y = 0;
  _process_cnt = 0;

}

// For offline processing
int64_t cDetect::ProcessData(short2_t* buf, size_t nPairs)
{
  _process_cnt = 0;

  for (size_t i = 0; i < nPairs; i++)
  {
    osMessageQueuePut(_clipQueue, buf++, 0, 1);
  }

  // clean_cnt may not be same as ADC count
  do
  {
    osDelay(10);
  } while (_process_cnt < nPairs);
	return 0;
}


void cDetect::Process(void *context)
{
  cDetect *pObj = (cDetect *)context;

  pObj->processThread();
}

void cDetect::processThread()
{
  short2_t xn;

  while (_continue)
  {
    if (osOK == osMessageQueueGet(_clipQueue, &xn, 0, 1))
    {
      process1(xn);
      process3(true);
      _process_cnt++;
    }
  }
}

//////////////////////////////////// Al's algorithm ///////////////////////////////////
void cDetect::process1(short2_t xn)
{
  // hysteresis
  int xthres = (_relState.prevCh0Level == 0) ? _param.adcThreshold_0_1 : _param.adcThreshold_1_0;
  int xch0 = (xn.x > xthres);
  xthres = (_relState.prevCh1Level == 0) ? _param.adcThreshold_0_1 : _param.adcThreshold_1_0;
  int xch1 = (xn.y > xthres);

  int newState = 2 * xch0 + xch1; // 0-3

  //if ((_relState.prevState == -1) && ((newState == 1) || (newState == 2))) 
  //{
  //  _relState.inputCnt += 1;
  //  return;
  //}

  _relState.prevState = (_relState.prevState < 0) ? newState : _relState.prevState;

  int stateIndex = stateTable[_relState.prevState][newState];

  int newDir = _relState.prevDir;
  int tCnt = _relState.tCnt;
  int cntInc = 0;
  float cntInc2 = 0;

  switch (stateIndex)
  {
  case 1:
  case 6:
  case 11:
  case 16:    // (newState == prevState)
    newDir = _relState.prevDir;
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
    cntInc = -1 * (_relState.prevDir == -1);
    cntInc2 = -0.5;
    break;
  case 12:    // (prevState == 2) & (newState == 3)
    newDir = 1;
    cntInc = 1 * (_relState.prevDir == 1);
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
    cntInc = 1 * (_relState.prevDir == 1);
    cntInc2 = 0.5;
    break;
  case 8:     // (prevState == 1) & (newState == 3)
    newDir = -1;
    cntInc = -1 * (_relState.prevDir == -1);
    cntInc2 = -0.5;
    break;
  case 14:    // (prevState == 3) & (newState == 1)
    newDir = 1;
    cntInc = 0;
    cntInc2 = 0.5;
    break;
  default:
//    printf("%d illegal state\n", _relState.inputCnt);
    newDir = 0;
    cntInc = 0;
    cntInc2 = 0;
    break;
  }

  tCnt = (_relState.prevState != newState) ? 1 : tCnt + 1;

  relCmd_t cmd;
  if (!_relCmdQueue.empty() )
  {
		cmd =  _relCmdQueue.back();
    cmd.posIndex = cmd.posIndex + cntInc;
    cmd.posIndex2 = cmd.posIndex2 + cntInc2;
  }
  else
  {
    cmd.posIndex = cntInc + _param.relOffset;
    cmd.posIndex2 = cntInc2 + _param.relOffset;
  }

  cmd.timeCnt = _relState.inputCnt + 1;
  cmd.state = newState;
  cmd.dir = newDir;
  cmd.cntInc = cntInc;
  cmd.tCnt = tCnt;
  cmd.cntInc2 = cntInc2;
	
  //_relState.prevCmd = _relCmdQueue.peek();
  _relCmdQueue.push(cmd);

  _relState.prevState = newState;
  _relState.prevDir = newDir;
  _relState.inputCnt += 1;
  _relState.tCnt = tCnt;
  process2(cmd);

}



void cDetect::process2(relCmd_t cmd )
{
  float2_t xout;
  float dt_ms = 1.0f / _param.adcFs_KHz;
  int index;

  if (_param.hiResEnable == 1)
  {
    index = 2 * cmd.posIndex2;
    index = (index < 0) ? 0 : index;
    index = (index >= _param.nBarcode2) ? _param.nBarcode2 - 1 : index;
    xout.x = _pBarcode2[index].x;       // mm
  }
  else
  {
    index = cmd.posIndex;
    index = (index < 0) ? 0 : index;
    index = (index >= _param.nBarcode1) ? _param.nBarcode1 - 1 : index;
    xout.x = _pBarcode1[index].x;       // mm
  }

  xout.y = cmd.timeCnt * dt_ms;       // ms
  _rel_cnt++;
	
  //if (!_relCmdQueue.empty()) {
  //  p_rcmd[krel] = relCmdQueue.back();
  //  krel++;
  //};

}

void cDetect::process3(bool popEnable)
{

  relCmd_t relCmd;
	
	relCmd = _relCmdQueue.peek();

  if (popEnable && (_relCmdQueue.count() > 1)) // leave 1 entry to accumulate over
  {
    _relCmdQueue.pop();
  }

  if (relCmd.state != _absState.prevState)
  {

    _absState.firstTransition = (_absState.firstTransition < 0 && _absState.prevState >= 0) ? relCmd.timeCnt - 1 : _absState.firstTransition;

    relCmd_t prevCmd = _relState.prevCmd;

    if (_absState.nHistory <= 2)
    {
      _absState.cmdHistory[_absState.nHistory] = relCmd; // low index is oldest
      _absState.nHistory += 1;
    }
    else
    {
      _absState.cmdHistory[0] = _absState.cmdHistory[1];
      _absState.cmdHistory[1] = _absState.cmdHistory[2];
      _absState.cmdHistory[2] = relCmd;
      //_absState.cmdHistory[3] = prevCmd;
      _absState.nHistory = 3;
    }

    if (relCmd.cntInc != 0)
    {
      _absState.pulseWidth = relCmd.timeCnt - _absState.prevPulseWidthTime - (_absState.nOut == 0); // width measured in time
      _absState.prevPulseWidthTime = relCmd.timeCnt;
    }

    if (_absState.nHistory == 3)
    {

      bool mask = (((_absState.cmdHistory[0].state == 0) && (_absState.cmdHistory[1].state == 2) && (_absState.cmdHistory[2].state == 3)) ||
        ((_absState.cmdHistory[0].state == 3) && (_absState.cmdHistory[1].state == 1) && (_absState.cmdHistory[2].state == 0)) ||
        ((_absState.cmdHistory[0].state == 0) && (_absState.cmdHistory[1].state == 1) && (_absState.cmdHistory[2].state == 3)) ||
        ((_absState.cmdHistory[0].state == 3) && (_absState.cmdHistory[1].state == 2) && (_absState.cmdHistory[2].state == 0)));

      if (mask)
      {

        int transitionTime = prevCmd.tCnt  * _absState.cmdHistory[2].dir;
        int transitionDir = _absState.cmdHistory[2].dir;

        float R = ((float)_absState.pulseWidth) / ((float)transitionTime);
        int cellWidth = 1 + (fabs(R) > _param.ratioThres);

        int time = _absState.cmdHistory[2].timeCnt; //_absState.prevTime; //_absState.cmdHistory[0].time; // should be -1 ?

        if (_absState.nOut == 0)
        {
          time = _absState.firstTransition;
          cellWidth = 1;
        }

        _absState.prevTime = time; //_absState.cmdHistory[0].timeCnt;

        int cellLevel = (_absState.cmdHistory[0].state == 3);
        int cellDir = _absState.prevDir;
        _absState.prevDir = transitionDir;

        // [1,2,3,4]: bit0_fwd1 bit1_fwd1 bit0_fwd2 bit1_fwd2, [-1,-2,-3,-4]: bit0_bwd1 bit1_bwd1 bit0_bwd2 bit1_bwd2

        _absState.command = cellDir * (cellLevel + 1 + 2 * (cellWidth - 1));

        absCmd_t absCmd;

        absCmd.cmd = _absState.command;
        absCmd.time = time;
        absCmd.cellWidth = cellWidth;
        absCmd.cellLevel = cellLevel;
        absCmd.cellDir = cellDir;
        absCmd.pulseWidth = _absState.pulseWidth;
        absCmd.transitionTime = transitionTime;
        absCmd.R = R;

          process4(absCmd);
          _absState.nOut += 1;

      }
    }

    _absState.prevState = relCmd.state;
  }

  _relState.prevCmd = relCmd;
}

// Input: absCmdQueue.
void cDetect::process4(absCmd_t absCmd) 
{
  int flushOnErr = 0;

  sensorQueue_t prevQ1 = _sensorQueue1;
  sensorQueue_t* Q1prev = &prevQ1;

  int prevPosition = _absState.prevPosition0;
  int err0 = 0;
  int err1 = 0;
  int expCmd = 0;

  switch (absCmd.cmd)
  {
  case 1: // % forward 0 bit , 1 width 0
    err0 = _sensorQueue0.Insert(0, 1, flushOnErr);
    err1 = _sensorQueue1.Insert(0, 1, flushOnErr);
    expCmd = (prevPosition < _param.nCodeSequence - 1) ? _pCodeSequence[prevPosition + 1] + 1 : 0;

    break;
  case 2: // forward 1 bit , 1 width 1
    err0 = _sensorQueue0.Insert(1, 1, flushOnErr);
    err1 = _sensorQueue1.Insert(1, 1, flushOnErr);
    expCmd = (prevPosition < _param.nCodeSequence - 1) ? _pCodeSequence[prevPosition + 1] + 1 : 0;
    break;
  case 3: // forward 0 bit , 2 width, 2
    err0 = _sensorQueue0.Insert(2, 1, flushOnErr);
    err1 = _sensorQueue1.Insert(2, 1, flushOnErr);
    expCmd = (prevPosition < _param.nCodeSequence - 1) ? _pCodeSequence[prevPosition + 1] + 1 : 0;
    break;
  case 4: // forward 1 bit , 2 width, 3
    err0 = _sensorQueue0.Insert(3, 1, flushOnErr);
    err1 = _sensorQueue1.Insert(3, 1, flushOnErr);
    expCmd = (prevPosition < _param.nCodeSequence - 1) ? _pCodeSequence[prevPosition + 1] + 1 : 0;
    break;
  case -1: // backward 0 bit , 1 width
    err0 = _sensorQueue0.Insert(0, -1, flushOnErr);
    err1 = _sensorQueue1.Insert(0, -1, flushOnErr);
    expCmd = (prevPosition > 1) ? -((int)_pCodeSequence[prevPosition - 1] + 1) : 0;
    break;
  case -2: // backward 1 bit , 1 width
    err0 = _sensorQueue0.Insert(1, -1, flushOnErr);
    err1 = _sensorQueue1.Insert(1, -1, flushOnErr);
    expCmd = (prevPosition > 1) ? -((int)_pCodeSequence[prevPosition - 1] + 1) : 0;
    break;
  case -3: // backward 0 bit , 2 width
    err0 = _sensorQueue0.Insert(2, -1, flushOnErr);
    err1 = _sensorQueue1.Insert(2, -1, flushOnErr);
    expCmd = (prevPosition > 1) ? -((int)_pCodeSequence[prevPosition - 1] + 1) : 0;
    break;
  case -4: // backward 1 bit , 2 width
    err0 = _sensorQueue0.Insert(3, -1, flushOnErr);
    err1 = _sensorQueue1.Insert(3, -1, flushOnErr);
    expCmd = (prevPosition > 1) ? -((int)_pCodeSequence[prevPosition - 1] + 1) : 0;
    break;
  case 0:
  default:
    break;
  }

  sensorQueueStatus_t status0 = _sensorQueue0.Position(_pCodeOut, _param.nCodeOut, _absState.nOut, err0, absCmd.cmd);
  sensorQueueStatus_t status1 = _sensorQueue1.Position(_pCodeOut, _param.nCodeOut, _absState.nOut, err1, absCmd.cmd);

  expCmd = (status0.state != 2) ? 0 : expCmd;

  _absState.prevPosition0 = status0.position;
  _absState.prevPosition1 = status1.position;

  if ((expCmd == absCmd.cmd) && (err0 == 0)) {
    _absState.lockCnt += 1;
  }
  else {
    _absState.lockCnt = 0;
  }

  if (_param.errorCorrect && (status1.valid == 0) && (status1.state == 2))
  {
    err1 = 1;
    int newcommand = 0;
    switch (absCmd.cmd)
    {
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

    int newerr = Q1prev->Insert(newbitValue, newdirection, flushOnErr);

    sensorQueueStatus_t newstatus = Q1prev->Position(_pCodeOut, _param.nCodeOut, _absState.nOut, newerr, newcommand);

    if (newstatus.valid == 1)
    {
      _sensorQueue1 = prevQ1;
      status1 = newstatus;
      err1 = newerr;
      _absState.errCnt += 1;
    }
  }
  if ((status0.position != status1.position) && (_absState.lockCnt > _param.nLock)) {
    _sensorQueue1 = _sensorQueue0;
    status1 = status0;
    _absState.upDateCnt += 1;
  }
  if (status1.position >= 0)
  {

    if (status1.valid)
    {
			_last_tick = TIM2->CNT;
      float3_t xout;

      int index = status1.position;

      int indexOffset = _absState.prevDir; //(absCmd.cmd > 0) - (absCmd.cmd < 0);
      index += indexOffset;

      index = (index < 0) ? 0 : index;
      index = (index >= _param.nBarcode1) ? _param.nBarcode1 - 1 : index;

      xout.x = _pBarcode1[index].x;       // mm
      xout.y = absCmd.time / _param.adcFs_KHz;                   // time_ms
      xout.z = (_absState.lockCnt); // > _param.nLock) ? 1 : 0;
			_abs_cnt++;
			
//      if ((fabs(xout.x - _absPos.x) > fMinMove))
//      {
//        _absPos.x = xout.x;
//        _absPos.y = xout.y;
//				// TODO - output '_absPos'
//      }

    }
  }
}

