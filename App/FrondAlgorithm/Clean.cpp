#include "Clean.h"
#include <Windows.h>

#ifndef M_PI
#define M_PI       3.14159265358979323846   // pi
#endif

cClean::cClean()
{
  _adc_cnt = 0;
  _clean_cnt = 0;
  _cleanState.sort0 = _cleanState.sort1 = nullptr;
  _cleanState.filterCoef = nullptr;
  _cleanState.filterData = nullptr;
  _bInitialized = false;
  _bContinue = true;
  _fpClean = nullptr;
  _baseFolder = string();
}
/// <summary>
/// </summary>
cClean::~cClean()
{
  _bContinue = false;
  _thd.join();

  _adcQueue.clear();
  _medianQueue.clear();
  _filterQueue.clear();

  SAFE_DELETE_ARRAY(_cleanState.sort0);
  SAFE_DELETE_ARRAY(_cleanState.sort0);
  SAFE_DELETE_ARRAY(_cleanState.sort1);
  SAFE_DELETE_ARRAY(_cleanState.filterCoef);
  SAFE_DELETE_ARRAY(_cleanState.filterData);

  if (nullptr != _fpClean)
  {
    fflush(_fpClean);
    fclose(_fpClean);
  }
  _fpClean = nullptr;
}

void cClean::Init(string& baseDir, config_t& cfg, cDetect* pDetect)
{
  std::string filename;
  //int nData;
  //long nFileSize;

  _pDetect = pDetect;

  if (_bInitialized)
  {
    resetClean();
    initCoef();
    return;
  }

  PreparePath(baseDir);  // end with '/'
  _baseFolder = baseDir;

  // this section replaces reading 'cleanParam.bin'
  filename = _baseFolder + "Param/cleanParam.bin";
  readStruct<cleanParam_t>(filename.c_str(), &_cleanParam);

  // override thresholds & frequency
  _cleanParam.adcFs_KHz = cfg.adcKHz;
  _cleanParam.initLevelCh[0].x = cfg.initLevelCh0_0;
  _cleanParam.initLevelCh[0].y = cfg.initLevelCh0_1;
  _cleanParam.initLevelCh[1].x = cfg.initLevelCh1_0;
  _cleanParam.initLevelCh[1].y = cfg.initLevelCh1_1;

  _adc_cnt = 0;

  initClean();

  _cleanState.sort0 = new uint32_t[_cleanState.medianROS]; // (unsigned int*)calloc(_cleanState.medianROS, sizeof(uint32_t)); // packed (value,index)
  _cleanState.sort1 = new uint32_t[_cleanState.medianROS]; // (unsigned int*)calloc(_cleanState.medianROS, sizeof(uint32_t)); // packed (value,index)
  _cleanState.filterCoef = new float[_cleanState.filterROS]; // (float*)calloc(_cleanState.filterROS, sizeof(float));          // filter coefficients
  _cleanState.filterData = new float2_t[_cleanState.filterROS]; //(float2_t*)calloc(_cleanState.filterROS, sizeof(float2_t));    // filter ROS

  initCoef(); // 

  _thd = std::thread(&cClean::processThread, this);
  _bInitialized = true;
}

void cClean::resetClean()
{
  int nMedian = _cleanParam.tmedian_ms * _cleanParam.adcFs_KHz;
  nMedian = (nMedian >> 1);

  SAFE_DELETE_ARRAY(_cleanState.sort0);
  SAFE_DELETE_ARRAY(_cleanState.sort1);
  SAFE_DELETE_ARRAY(_cleanState.filterCoef);
  SAFE_DELETE_ARRAY(_cleanState.filterData);

  _cleanState.medianCenterIndex = nMedian; // index start from 0
  _cleanState.medianROS = (nMedian << 1) + 1;  // odd

  _cleanState.medianInputCnt = 0;
  _cleanState.medianOutputCnt = 0;


  int nFilter = _cleanParam.tfilter_ms * _cleanParam.adcFs_KHz;
  nFilter = (nFilter >> 1);

  _cleanState.filterCenterIndex = nFilter;
  _cleanState.filterROS = (nFilter << 1) + 1;  // odd

  _cleanState.filterInputCnt = 0;
  _cleanState.filterOutputCnt = 0;

  _cleanState.filterHead = 0;      // points to next available entry (for latest data)
  _cleanState.filterTail = 0;      // points to earliest data

  _cleanState.sort0 = new uint32_t[_cleanState.medianROS]; // (unsigned int*)calloc(_cleanState.medianROS, sizeof(uint32_t)); // packed (value,index)
  _cleanState.sort1 = new uint32_t[_cleanState.medianROS]; // (unsigned int*)calloc(_cleanState.medianROS, sizeof(uint32_t)); // packed (value,index)
  _cleanState.filterCoef = new float[_cleanState.filterROS]; // (float*)calloc(_cleanState.filterROS, sizeof(float));          // filter coefficients
  _cleanState.filterData = new float2_t[_cleanState.filterROS]; //(float2_t*)calloc(_cleanState.filterROS, sizeof(float2_t));    // filter ROS


  for (int k = 0; k < 2; k++)
  {
    _cleanState.levelCh[k].x = (float)(_cleanParam.initLevelCh[k].x) * _cleanParam.Qadc;
    _cleanState.levelCh[k].y = (float)(_cleanParam.initLevelCh[k].y) * _cleanParam.Qadc;

    _cleanState.levelIirCh[k].x = _cleanState.levelCh[k].x;
    _cleanState.levelIirCh[k].y = _cleanState.levelCh[k].y;

    _cleanState.thresCh[k] = (_cleanState.levelCh[k].x + _cleanState.levelCh[k].y) * 0.5f;
  }

  _adcQueue.clear();
  _medianQueue.clear();
  _filterQueue.clear();

  if (nullptr != _fpClean)
  {
    fflush(_fpClean);
  }

}

void cClean::initClean()
{
  int nMedian = _cleanParam.tmedian_ms * _cleanParam.adcFs_KHz;
  nMedian = (nMedian >> 1);

  _cleanState.medianCenterIndex = nMedian; // index start from 0
  _cleanState.medianROS = (nMedian << 1) + 1;  // odd

  _cleanState.medianInputCnt = 0;
  _cleanState.medianOutputCnt = 0;

  int nFilter = _cleanParam.tfilter_ms * _cleanParam.adcFs_KHz;
  nFilter = (nFilter >> 1);

  _cleanState.filterCenterIndex = nFilter;
  _cleanState.filterROS = (nFilter << 1) + 1;  // odd

  _cleanState.filterInputCnt = 0;
  _cleanState.filterOutputCnt = 0;

  _cleanState.filterHead = 0;      // points to next available entry (for latest data)
  _cleanState.filterTail = 0;      // points to earliest data

  for (int k = 0; k < 2; k++)
  {
    _cleanState.levelCh[k].x = (float)(_cleanParam.initLevelCh[k].x) * _cleanParam.Qadc;
    _cleanState.levelCh[k].y = (float)(_cleanParam.initLevelCh[k].y) * _cleanParam.Qadc;

    _cleanState.levelIirCh[k].x = _cleanState.levelCh[k].x;
    _cleanState.levelIirCh[k].y = _cleanState.levelCh[k].y;

    _cleanState.thresCh[k] = (_cleanState.levelCh[k].x + _cleanState.levelCh[k].y) * 0.5f;
  }

}

void cClean::initCoef()
{
  float delta = (float)(2.0 * M_PI / _cleanState.filterROS);
  float xarg = -((float)_cleanState.filterCenterIndex) * delta;
  float xsum = 0;

  for (int i = 0; i < _cleanState.medianROS; i++)
  {
    _cleanState.sort0[i] = _cleanState.sort1[i] = 0;
  }
  for (int k = 0; k < _cleanState.filterROS; k++)
  {
    _cleanState.filterCoef[k] = 0.5f + 0.5f * cosf(xarg);
    xarg += delta;
    xsum += _cleanState.filterCoef[k];
  }
  for (int k = 0; k < _cleanState.filterROS; k++)
  {
    _cleanState.filterCoef[k] = _cleanState.filterCoef[k] / xsum;
  }
}


void cClean::insertionSort(unsigned int *array, int size)
{

  for (int i = 1; i < size; i++)
  {
    unsigned int key = array[i];   // take value
    int j = i;
    while ((j > 0) && (array[j - 1] > key))
    {
      array[j] = array[j - 1];
      j--;
    }
    array[j] = key;   // insert in right place
  }
}

void cClean::insertSample(unsigned int *array, int size, unsigned short xn)
{

  for (int k = 0; k < size; k++)
  {
    unsigned int yvalue = array[k] & 0xffff0000;
    unsigned int yindex = array[k] & 0x0000ffff;
    if (yindex == 0)
    {
      yindex = size - 1;
      yvalue = xn << 16;
    }
    else
    {
      yindex = yindex - 1;
    }
    array[k] = yvalue | yindex;
  }
}

void cClean::cleanProcess0(ushort2_t xn)
{
  int inCnt = _cleanState.medianInputCnt;

  if (inCnt < _cleanState.medianROS)
  {
    _cleanState.sort0[inCnt] = (xn.x << 16) | inCnt;
    _cleanState.sort1[inCnt] = (xn.y << 16) | inCnt;
    _cleanState.medianInputCnt += 1;
  }
  else
  {
    ushort2_t yn;
    insertionSort(_cleanState.sort0, _cleanState.medianROS);
    insertionSort(_cleanState.sort1, _cleanState.medianROS);

    yn.x = _cleanState.sort0[_cleanState.medianCenterIndex] >> 16;
    yn.y = _cleanState.sort1[_cleanState.medianCenterIndex] >> 16;

    //_medianQueue.push_back(yn);
    _cleanState.medianOutputCnt += 1;

    insertSample(_cleanState.sort0, _cleanState.medianROS, xn.x);
    insertSample(_cleanState.sort1, _cleanState.medianROS, xn.y);
    _cleanState.medianInputCnt += 1;
    cleanProcess1(yn);
  }
}

void cClean::cleanProcess1(ushort2_t xn)
{
  //if (_medianQueue.empty())
  //{
  //  return;
  //}

  //ushort2_t xn = _medianQueue.front();
  //zn.x = xn.x * _cleanParam.Qadc;
  //zn.y = xn.y * _cleanParam.Qadc;
  //_medianQueue.pop_front();

  float2_t zn(xn, _cleanParam.Qadc);

  int inCnt = _cleanState.filterInputCnt;

  if (inCnt < _cleanState.filterROS)
  {
    _cleanState.filterData[_cleanState.filterHead] = zn;
    _cleanState.filterInputCnt += 1;
    _cleanState.filterHead += 1;
    _cleanState.filterHead = (_cleanState.filterHead == _cleanState.filterROS) ? 0 : _cleanState.filterHead;
  }
  else
  {
    float2_t xsum;
    //xsum.x = 0;
    //xsum.y = 0;
    int ptr = _cleanState.filterTail;
    for (int k = 0; k < _cleanState.filterROS; k++)
    {
      float coef = _cleanState.filterCoef[k];
      float2_t an = _cleanState.filterData[ptr];
      xsum.x += an.x * coef;
      xsum.y += an.y * coef;
      ptr += 1;
      ptr = (ptr == _cleanState.filterROS) ? 0 : ptr;
    }

    _filterQueue.push_back(xsum);
    _cleanState.filterOutputCnt += 1;

    ptr = _cleanState.filterTail + 1;
    _cleanState.filterTail = (ptr == _cleanState.filterROS) ? 0 : ptr;

    _cleanState.filterData[_cleanState.filterHead] = zn;
    _cleanState.filterInputCnt += 1;
    _cleanState.filterHead += 1;
    _cleanState.filterHead = (_cleanState.filterHead == _cleanState.filterROS) ? 0 : _cleanState.filterHead;

    cleanProcess2(xsum);
  }
}

void cClean::cleanProcess2(float2_t xn)
{
  //if (_filterQueue.empty())
  //{
  //  return;
  //}

  float arg[2];
  //float2_t xn = _filterQueue.front();

  //_filterQueue.pop_front();

  for (int kch = 0; kch < 2; kch++)
  {
    float xd = (kch == 0) ? xn.x : xn.y;

    if (xd < _cleanState.thresCh[kch])     // ch kch is low
    {
      _cleanState.levelIirCh[kch].x = _cleanParam.levelIirCoef * _cleanState.levelIirCh[kch].x + (1 - _cleanParam.levelIirCoef) * xd;
    }
    else                                // ch kch is high
    {
      _cleanState.levelIirCh[kch].y = _cleanParam.levelIirCoef * _cleanState.levelIirCh[kch].y + (1 - _cleanParam.levelIirCoef) * xd;
    }
    _cleanState.thresCh[kch] = 0.5f * (_cleanState.levelIirCh[kch].x + _cleanState.levelIirCh[kch].y);

    arg[kch] = xd - _cleanState.thresCh[kch];
  }

  xn.x = 2.0f / (1.0f + expf(-_cleanParam.levelClipFactor * arg[0])) - 1.0f;
  xn.y = 2.0f / (1.0f + expf(-_cleanParam.levelClipFactor * arg[1])) - 1.0f;

  ushort2_t yn;

  yn.x = (uint16_t)(xn.x * 65000);
  yn.y = (uint16_t)(xn.y * 65000);

  _pDetect->AddCleanedSample(yn);

  if (nullptr != _fpClean)
    fwrite(&yn, sizeof(short2_t), 1, _fpClean);
  _clean_cnt++;
}


void cClean::processThread()
{
  ushort2_t xn;

  while (_bContinue)
  {
    if (_adcQueue.pop(xn))
    {
      cleanProcess0(xn);
      //cleanProcess1();
      //cleanProcess2();
      _adc_cnt++;
    }
  }
}


void cClean::Reset()
{
  //resetClean();
  //initCoef();
}


// 'name' not include folder or extension
void cClean::EnableArchiving(string name)
{
  string filename = _baseFolder + "Data/" + name + ".clean";

  if (nullptr != _fpClean)
  {
    fflush(_fpClean);
    fclose(_fpClean);
  }
  fopen_s(&_fpClean, filename.c_str(), "wb");
}






