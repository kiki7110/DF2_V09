#include "Process.h"



/// <summary>
/// 'folder' - BASE FOLDER WHERE CONFIG FILES ARE STORED
/// 'pfn' - a function pointer to callback, ittakes a float as absolute position. 'pfn' can be NULL.
/// 'config' - settings. Replaces 'param.bin' and 'cleanparam.bin'
/// </summary>
extern "C" FRONDAPI void InitAlgorithm(const char* folder, LocationCallback pfn, config_t& config)
{
  std::string filename;
  int nData;
  long nFileSize;

  cleanParam_t* p_cleanParam = &s_cleanParam;
  cleanState_t* p_cleanState = &s_cleanState;
  if (s_bInitialized)
  {
    resetClean(p_cleanParam, p_cleanState);
    initCoef(p_cleanState);
    return;
  }

  BaseFolder = folder;
  InitDetector(config, pfn); // chain to location detecting phase

  // this section replaces reading 'cleanParam.bin'
  p_cleanParam->Qadc = config.Qadc;
  p_cleanParam->adcFs_KHz = config.adcKHz;    
  p_cleanParam->tmedian_ms = config.tmedian_ms;  
  p_cleanParam->tfilter_ms = config.tfilter_ms;  
  p_cleanParam->initLevelCh[0].x = config.initLevelCh0_0;  
  p_cleanParam->initLevelCh[0].y = config.initLevelCh0_1;
  p_cleanParam->initLevelCh[1].x = config.initLevelCh1_0;
  p_cleanParam->initLevelCh[1].y = config.initLevelCh1_1;
  p_cleanParam->levelIirCoef = config.levelIirCoef;
  p_cleanParam->levelClipFactor = config.levelClipFactor;

  initClean(p_cleanParam, p_cleanState);

  int sortSize_byte = p_cleanState->medianROS; // *sizeof(unsigned int);
  p_cleanState->sort0 = new uint32_t[sortSize_byte]; // (unsigned int*)malloc(sortSize_byte); // packed (value,index)
  p_cleanState->sort1 = new uint32_t[sortSize_byte]; // (unsigned int*)malloc(sortSize_byte); // packed (value,index)

  p_cleanState->filterCoef = new float[p_cleanState->filterROS]; // (float*)malloc(p_cleanState->filterROS * sizeof(float));          // filter coefficients
  p_cleanState->filterData = new float2_t[p_cleanState->filterROS]; //(float2_t*)malloc(p_cleanState->filterROS * sizeof(float2_t));    // filter ROS

  initCoef(p_cleanState);

  _thread = std::thread(CleanProcess, p_cleanParam, p_cleanState);
  s_bInitialized = true;
}

extern "C" FRONDAPI void ResetState()
{
  resetClean(&s_cleanParam, &s_cleanState);

  initCoef(&s_cleanState);

  adcQueue.clear();    
  clear_queue<ushort2_t>(medianQueue);
  clear_queue<float2_t>(filterQueue);

  ResetDetector();

  adc_cnt = clean_cnt = 0;
}

////  Interface to C# data receiver (ADC data from board)
// this is used for processing continuous stream of packet
extern "C" FRONDAPI void OnPacketData(ushort2_t * buf, int32_t nPairs)
{
  for (int i = 0; i < nPairs; i++)
  {
    adcQueue.push(buf[i]);
  }
}


// 'OnAdcData' is for processing data from a file contains ADC data (.adc, or .bin'), 
//  returns process time in microseconds
// 'buf' is interleaved array of 2 channels. 
extern "C" FRONDAPI int64_t OnAdcData(ushort2_t * buf, int32_t nPairs)
{
  std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
  adc_cnt = clean_cnt = 0;

  for (int i = 0; i < nPairs; i++)
  {
    adcQueue.push(buf[i]);
  }

  // clean_cnt may not be same as ADC count
  do { std::this_thread::sleep_for(std::chrono::milliseconds(10)); } while (adc_cnt < nPairs);

  std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();
  return std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
}

extern "C" FRONDAPI void StopArchiving()
{
  if (nullptr != fpClean)
  {
    fflush(fpClean);
    fclose(fpClean);
  }
  fpClean = nullptr;
  CloseDetectArchive();
}
extern "C" FRONDAPI void StartArchiving(const char* file_name)
{
  std::string filename = BaseFolder + "\\Data\\" + file_name + ".clean";

  StopArchiving();
  OpenDetectArchive(file_name);
  fopen_s(&fpClean, filename.c_str(), "wb");
}

/// <summary>
/// release resources
/// </summary>
void Cleanup()
{
  s_bContinue = false;
  _thread.join();

  adcQueue.clear();     
  clear_queue<ushort2_t>(medianQueue);
  clear_queue<float2_t> (filterQueue);

  clipQueue.clear();     

  delete []s_cleanState.sort0;
  delete []s_cleanState.sort1;
  delete []s_cleanState.filterCoef;
  delete []s_cleanState.filterData;

  ReleaseDector();
}

////////////////////////////////////////

//////////////////////////////////////////////////////////////////////////////////
extern std::string BaseFolder;

// Callback provided by C#

static std::string _baseFolder;
static std::thread _thread;
static bool s_bInitialized = false;



/// <summary>
///  This is for process cleaned data
/// </summary>
/// <param name="buf"></param>
/// <param name="nPairs"></param>
/// <returns></returns>
extern "C" FRONDAPI int64_t OnCleanData(short2_t * buf, int32_t nPairs)
{
  std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
  process_cnt = 0;

  for (int i = 0; i < nPairs; i++)
  {
    clipQueue.push(buf[i]);
  }

  // clean_cnt may not be same as ADC count
  do { std::this_thread::sleep_for(std::chrono::milliseconds(10)); } while (process_cnt < nPairs);

  std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();
  return std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
}

