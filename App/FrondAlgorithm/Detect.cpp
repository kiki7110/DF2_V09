#include "Detect.h"
#include <iostream>
#include <Windows.h>

using namespace std;

RelativeCallback pfnRelCallback = nullptr;
AbsoluteCallback pfnAbsCallback = nullptr;

const float fMinMove = 0.1f;

const int stateTable[4][4] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };

cDetect::cDetect(): _relPos(0, 0), _absPos(0, 0)
{
  _pBarcode1 = _pBarcode2 = nullptr;
  _pCodeOut = nullptr;
  _fpRelOut = _fpAbsOut = nullptr;
  _process_cnt = 0;
  _continue = true;
  _bInitialized = false;
  _baseFolder = string();
  _pCodeSequence = nullptr;
}

cDetect::~cDetect()
{
  if (_bInitialized)
  {
    _continue = false; // set flag

    _thd.join();

    clearQueues();

    delete[] _pBarcode1;
    delete[] _pBarcode2;
    delete[] _pCodeOut;
    delete[] _pCodeSequence;

    if (nullptr != _fpAbsOut)
    {
      fflush(_fpAbsOut);
      fclose(_fpAbsOut);
    }
    if (nullptr != _fpRelOut)
    {
      fflush(_fpRelOut);
      fclose(_fpRelOut);
    }

    _fpAbsOut = _fpRelOut = nullptr;
  }
  _bInitialized = false;
}
void cDetect::clearQueues()
{
  _clipQueue.clear();
  _relCmdQueue.clear();
  _absCmdQueue.clear();
}

void cDetect::EnableArchiving(string& name)
{
  if (nullptr != _fpRelOut)
  {
    fflush(_fpRelOut);
    fclose(_fpRelOut);
  }
  string filename = _baseFolder + "Data/" + name + ".rel";
  fopen_s(&_fpRelOut, filename.c_str(), "wb");

  if (nullptr != _fpAbsOut)
  {
    fflush(_fpAbsOut);
    fclose(_fpAbsOut);
  }
  filename = _baseFolder + +"Data/" + name + ".abs";
  fopen_s(&_fpAbsOut, filename.c_str(), "wb");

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

  if (nullptr != _fpRelOut)
    fflush(_fpRelOut);

  if (nullptr != _fpAbsOut)
    fflush(_fpAbsOut);

}

// For simulation
int64_t cDetect::ProcessData(ushort2_t* buf, size_t nPairs)
{
  std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
  _process_cnt = 0;

  for (size_t i = 0; i < nPairs; i++)
  {
    _clipQueue.push(buf[i]);
  }

  // clean_cnt may not be same as ADC count
  do
  {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  } while (_process_cnt < nPairs);

  std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();
  return std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
}

void cDetect::Init(string& baseDir, config_t& cfg)
{

  if (_bInitialized)
  {
    Reset();
    return;
  }
  memcpy(&_cfg, &cfg, sizeof(config_t));

  PreparePath(baseDir); // end with '/'
  _baseFolder = baseDir;

  // 'Param' is barcode dependent
  string paramDir = _baseFolder + "Param/Default/";
  std::string filename = paramDir + "param.bin";

  // load default bar codes
  LoadParameterFile(paramDir);

  _thd = std::thread(&cDetect::processThread, this);

  _bInitialized = true;
}

/// <summary>
/// Load parameter and re-init 
/// </summary>
/// <param name="newfile"></param>
void cDetect::LoadParameterFile(string folder)
{
  size_t nData;
  std::string filename;

  PreparePath(folder);

  SAFE_DELETE_ARRAY(_pBarcode1);
  SAFE_DELETE_ARRAY(_pBarcode2);
  SAFE_DELETE_ARRAY(_pCodeOut);
  SAFE_DELETE_ARRAY(_pCodeSequence);

  filename = folder + "param.bin";
  readStruct<param_t>(filename.c_str(), &_param);


  filename = folder + "/barcode1.bin";
  nData = readArray<float2_t>(filename.c_str(), &_pBarcode1);

  filename = folder + "/barcode2.bin";
  nData = readArray<float2_t>(filename.c_str(), &_pBarcode2);

  filename = folder + "/codeOut.bin";
  nData = readArray<uint64_t>(filename.c_str(), &_pCodeOut);

  filename = folder + "/codeSequence.bin";
  nData = readArray<uint32_t>(filename.c_str(), &_pCodeSequence);

  //_cfg.newParam = 0;

  //override thresholds & freq. Thresholds are not important since we had clean
  _param.adcFs_KHz = _cfg.adcKHz;
  _param.adcThreshold_0_1 = _cfg.Thresh_0_1;
  _param.adcThreshold_1_0 = _cfg.Thresh_1_0;
  _param.hiResEnable = _cfg.hiResEnable;
  _param.errorCorrect = _cfg.errorCorrect;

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


//void __cdecl cDetect::Process(void *context)
//{
//  cDetect *pObj = (cDetect *)context;
//
//  pObj->processThread();
//}

void cDetect::processThread()
{
  ushort2_t xn;

  while (_continue)
  {
    if (_clipQueue.pop(xn))
    {
      process1(xn);
      //process2();
      process3(true);
      //process4(true);
      _process_cnt++;
    }
  }
}

//////////////////////////////////// Al's algorithm ///////////////////////////////////
void cDetect::process1(ushort2_t xn) //, std::queue<relCmd_t> *cmdQueue, param_t * param, relState_t * state)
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
    printf("%d illegal state\n", _relState.inputCnt);
    newDir = 0;
    cntInc = 0;
    cntInc2 = 0;
    break;
  }

  tCnt = (_relState.prevState != newState) ? 1 : tCnt + 1;

  relCmd_t cmd;

  cmd.timeCnt = _relState.inputCnt + 1;
  cmd.state = newState;
  cmd.dir = newDir;
  cmd.cntInc = cntInc;
  cmd.tCnt = tCnt;
  cmd.cntInc2 = cntInc2;

  if (!_relCmdQueue.empty())
  {
    cmd.posIndex = _relCmdQueue.back().posIndex + cntInc;
    cmd.posIndex2 = _relCmdQueue.back().posIndex2 + cntInc2;
  }
  else
  {
    cmd.posIndex = cntInc + _param.relOffset;
    cmd.posIndex2 = cntInc2 + _param.relOffset;
  }

  //_relState.prevCmd = _relCmdQueue.front();
  _relCmdQueue.push_back(cmd);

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
  
  //if (!_relCmdQueue.empty()) {
  //  p_rcmd[krel] = relCmdQueue.back();
  //  krel++;
  //};


  // ---> output to file
  if (nullptr != _fpRelOut)
    fwrite(&xout, sizeof(float2_t), 1, _fpRelOut);

  //// 08/18 stop sending relative
  //if (nullptr != pfnRelCallback)
  //{
  //  if ((fabs(xout.x - _relPos.x) > fMinMove))// || (fabs(xout.y - _relPos.y) > 30.0f))
  //  {
  //    _relPos = xout;
  //    (*pfnRelCallback)(_relPos.x);
  //  }
  //}
}

void cDetect::process3(bool popEnable)
{

  //if (_relCmdQueue.empty())
  //{
  //  return;
  //}

  relCmd_t relCmd = _relCmdQueue.front();

  if (popEnable && (_relCmdQueue.size() > 1)) // leave 1 entry to accumulate over
  {
    _relCmdQueue.pop_front();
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

// Input: absCmdQueue. Out: absOutQueue

void cDetect::process4(absCmd_t absCmd) //bool popEnable)
{
  int flushOnErr = 0;
  //if (_absCmdQueue.empty())
  //  return;
  //absCmd_t absCmd;
  //if (_absCmdQueue.front(absCmd))

    //if (popEnable) // leave 1 entry to accumulate over
    //{
    //  _absCmdQueue.pop_front(); // .pop_front();
    //}
  //{
  //  // processfix code
  //  int currentPosition = _sensorQueue.CurrentPosition(_pCodeOut, _param.nCodeOut);
  //  if ((absCmd.cmd >= 0) && (currentPosition >= 2)) { // currentPosition = 2 ==> max position
  //    return;
  //  };
  //  if ((absCmd.cmd <= 0) && (currentPosition <= -2)) { // currentPosition = -2 ==> min position
  //    return;
  //  };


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
    //printf("update: %d\n",absState->upDateCnt);
  }
  if (status1.position >= 0)
  {

    if (status1.valid)
    {
      float3_t xout;

      int index = status1.position;

      int indexOffset = _absState.prevDir; //(absCmd.cmd > 0) - (absCmd.cmd < 0);
      index += indexOffset;

      index = (index < 0) ? 0 : index;
      index = (index >= _param.nBarcode1) ? _param.nBarcode1 - 1 : index;

      xout.x = _pBarcode1[index].x;       // mm
      xout.y = absCmd.time / _param.adcFs_KHz;                   // time_ms
      xout.z = (_absState.lockCnt); // > _param.nLock) ? 1 : 0;

      if (nullptr != _fpAbsOut)
        fwrite(&xout, sizeof(float3_t), 1, _fpAbsOut);

      //absOutQueue->push(xout);
      //if (!_absCmdQueue.empty()) 
      //{
      //  _absCmdQueue.pop_front();
      //}      
      if (nullptr != pfnAbsCallback)
      {
        if ((fabs(xout.x - _absPos.x) > fMinMove))
        {
          _absPos.x = xout.x;
          _absPos.y = xout.y;
          (*pfnAbsCallback)(xout.x, xout.z);
        }
      }

    }
  }
}

//// input is relative position
//void cDetect::updatePosition(float2_t newRel)
//{
//  float2_t r(newRel);  // make a copy
//
//  // every > 0.1mm change, or every 100ms
//  if ( (fabs(r.x - _relPos.x) > 0.1f) || (fabs(r.y - _relPos.y) > 100.0f) )
//  {
//    _relPos = r;
//    (*pfnCallback)(_absPos.x, _relPos.x);
//  }
//}

