#include "stm32h7xx_hal.h"
#include "Clean.h"

#ifndef M_PI
#define M_PI       3.1415926f   // pi
#endif

#define ADC_QUEUE_SIZE		512

extern void cleanDataCallback(sample2_t sample);

//------------------------------------------------//
cClean::cClean():
	_stack(nullptr),
  _adc_cnt(0),
	_start_tick(0),
	_slotAdcData(this, &cClean::onSample),
  _thd(nullptr),
  _bInitialized(false),
  _bContinue(true),
  _cleanParam(),
  _cleanState(),
  _adcQueue(NULL)
{
}
/// <summary>
/// </summary>
cClean::~cClean()
{
  _bContinue = false;
  osThreadTerminate(_thd);

  osMessageQueueReset(_adcQueue);

  SAFE_DELETE_ARRAY(_cleanState.sort0);
  SAFE_DELETE_ARRAY(_cleanState.sort0);
  SAFE_DELETE_ARRAY(_cleanState.sort1);
  SAFE_DELETE_ARRAY(_cleanState.filterCoef);
  SAFE_DELETE_ARRAY(_cleanState.filterData);
	
  osMessageQueueDelete(_adcQueue);
	SAFE_DELETE_ARRAY(_stack);
  _adcQueue = NULL;
}

cleanParam_t* cClean::GetCleanParamPtr() 
{ 
	return &_cleanParam; 
}

void cClean::setThresholds(ushort2_t& t, uint8_t chn)
{
	assert_param(chn <= 1);
	_cleanParam.initLevelCh[chn] = t;   // channel 0 initial level, [low high]
}

void cClean::GetThreaholds(float2_t* t)
{
	t->x = _cleanState.thresCh[0];
	t->y = _cleanState.thresCh[1];
}

void cClean::onSample(ushort2_t sample)
{
	osMessageQueuePut(_adcQueue, &sample, 0, 0);
}
ISlot<ushort2_t>& cClean::getSlot() 
{ 
	return static_cast<ISlot<ushort2_t>&>(_slotAdcData);
}

void cClean::Init(cleanParam_t* param)
{
	osThreadAttr_t attr = {.stack_mem = NULL, .stack_size = 2048};
	
	_cleanParam = *param;

	resetClean();
	initCoef();
	
  _adc_cnt = 0;

	
  initClean();

  initCoef(); 

	if (true == _bInitialized)
	{
		_bContinue = true;
		osMessageQueueDelete(_adcQueue);
		osThreadTerminate(_thd);
	}

	_adcQueue = osMessageQueueNew(ADC_QUEUE_SIZE, sizeof(ushort2_t), NULL);

	_thd = osThreadNew(&cClean::processThread, this, &attr);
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

  _cleanState.medianCenterIndex = nMedian; 
  _cleanState.medianROS = (nMedian << 1) + 1; 

  _cleanState.medianInputCnt = 0;
  _cleanState.medianOutputCnt = 0;


  int nFilter = _cleanParam.tfilter_ms * _cleanParam.adcFs_KHz;
  nFilter = (nFilter >> 1);

  _cleanState.filterCenterIndex = nFilter;
  _cleanState.filterROS = (nFilter << 1) + 1;  

  _cleanState.filterInputCnt = 0;
  _cleanState.filterOutputCnt = 0;

  _cleanState.filterHead = 0;     
  _cleanState.filterTail = 0;     

  _cleanState.sort0 = new uint32_t[_cleanState.medianROS]; 
  _cleanState.sort1 = new uint32_t[_cleanState.medianROS]; 
  _cleanState.filterCoef = new float[_cleanState.filterROS]; 
  _cleanState.filterData = new float2_t[_cleanState.filterROS]; 


  for (int k = 0; k < 2; k++)
  {
    _cleanState.levelCh[k].x = (float)(_cleanParam.initLevelCh[k].x) * _cleanParam.Qadc;
    _cleanState.levelCh[k].y = (float)(_cleanParam.initLevelCh[k].y) * _cleanParam.Qadc;

    _cleanState.levelIirCh[k].x = _cleanState.levelCh[k].x;
    _cleanState.levelIirCh[k].y = _cleanState.levelCh[k].y;

    _cleanState.thresCh[k] = (_cleanState.levelCh[k].x + _cleanState.levelCh[k].y) * 0.5f;
  }


}

void cClean::initClean()
{
  int nMedian = _cleanParam.tmedian_ms * _cleanParam.adcFs_KHz;
  nMedian = (nMedian >> 1);

  _cleanState.medianCenterIndex = nMedian; 
  _cleanState.medianROS = (nMedian << 1) + 1;  

  _cleanState.medianInputCnt = 0;
  _cleanState.medianOutputCnt = 0;

  int nFilter = _cleanParam.tfilter_ms * _cleanParam.adcFs_KHz;
  nFilter = (nFilter >> 1);

  _cleanState.filterCenterIndex = nFilter;
  _cleanState.filterROS = (nFilter << 1) + 1; 

  _cleanState.filterInputCnt = 0;
  _cleanState.filterOutputCnt = 0;

  _cleanState.filterHead = 0;  
  _cleanState.filterTail = 0;  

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

    _cleanState.medianOutputCnt += 1;

    insertSample(_cleanState.sort0, _cleanState.medianROS, xn.x);
    insertSample(_cleanState.sort1, _cleanState.medianROS, xn.y);
    _cleanState.medianInputCnt += 1;
    cleanProcess1(yn);
  }
}

void cClean::cleanProcess1(ushort2_t xn)
{
  float2_t zn(xn.x * _cleanParam.Qadc, xn.y * _cleanParam.Qadc);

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

  float arg[2];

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

  xn.x = 2.0f / (1.0f + expf(-_cleanParam.levelClipFactor * arg[0])) - 1.0f;  // (0 - 1]
  xn.y = 2.0f / (1.0f + expf(-_cleanParam.levelClipFactor * arg[1])) - 1.0f;

  sample2_t yn;

  yn.x = (sample_t)(xn.x * 65000);
  yn.y = (sample_t)(xn.y * 65000);

  cleanDataCallback(yn);

}

void cClean::cleanLoop()
{
  ushort2_t xn;

  while (_bContinue)
  {
    if (osOK == osMessageQueueGet(_adcQueue, &xn, 0, 1))
    {
      cleanProcess0(xn);
      _adc_cnt++;
    }
  }

}
void cClean::processThread(void* context)
{
  cClean* pObj = (cClean*)context;

	pObj->cleanLoop();
  osThreadExit();
}


void cClean::Reset()
{
  //resetClean();
  //initCoef();
}







