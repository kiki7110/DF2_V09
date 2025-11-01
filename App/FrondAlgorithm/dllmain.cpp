// dllmain.cpp : Defines the entry point for the DLL application.
#include "pch.h"
#include "Detect.h"
#include "Clean.h"
#include <cassert>

#ifdef _USRDLL
  #define FRONDAPI __declspec(dllexport)
#else
  #define FRONDAPI 
#endif

extern RelativeCallback pfnRelCallback;
extern AbsoluteCallback pfnAbsCallback;

cClean* clean = nullptr;
cDetect* detect = nullptr;

string baseFolder = string();
static config_t config;

/// <summary>
/// 'folder' - BASE FOLDER WHERE CONFIG FILES ARE STORED
/// 'pfn' - a function pointer to callback, ittakes a float as absolute position. 'pfn' can be NULL.
/// 'config' - settings. Replaces 'param.bin' and 'cleanparam.bin'
/// </summary>
extern "C" FRONDAPI void InitAlgorithm(const char* folder, RelativeCallback pfnRel, AbsoluteCallback pfnAbs, config_t& cfg)
{
  baseFolder = folder;
  PreparePath(baseFolder);

  memcpy(&config, &cfg, sizeof(config_t));

  pfnRelCallback = pfnRel;
  pfnAbsCallback = pfnAbs;

  if (nullptr == clean)
  {
    clean = new cClean();
    detect = new cDetect();

    clean->Init(baseFolder, config, detect);
    detect->Init(baseFolder, config);
  }
}

/// 'folder' - BASE FOLDER WHERE CONFIG FILES ARE STORED
/// </summary>
extern "C" FRONDAPI void ReloadParameters(const char* folder)
{
  assert(clean != nullptr && detect != nullptr);

  string paramDir = string(folder);
  detect->LoadParameterFile(paramDir);

  clean->Reset();
  detect->Reset();
}

// reset parameters, queues and state variables
extern "C" FRONDAPI void ResetState()
{
  if (nullptr != clean)
  {
    clean->Reset();
  }
  if (nullptr != detect)
  {
    detect->Reset();
  }

}

////  Interface to C# data receiver (ADC data from board)
// this is used for processing continuous stream of packet
extern "C" FRONDAPI void OnPacket(ushort2_t* buf, int32_t nPairs)
{
  clean->Process<ushort2_t>(buf, nPairs);
}

// for injecting proprecessed data
extern "C" FRONDAPI void OnCleanData(ushort2_t * buf, int32_t nPairs)
{
  detect->ProcessData( buf, nPairs);
}

// Enable storing intermediate results
extern "C" FRONDAPI void EnableArchiving(const char* name_no_ext)
{
  string file_name = name_no_ext;
  clean->EnableArchiving(file_name);
  detect->EnableArchiving(file_name);
}

// finalize stored date files
extern "C" FRONDAPI void CloseArchive()
{
  clean->CloseArchive();
  detect->CloseArchive();
}


extern "C" FRONDAPI void SetCleanThreshold(int sel, uint16_t T)
{
  cleanParam_t* pParam = clean->GetCleanParamPtr();

  switch (sel)
  {
  case 0: pParam->initLevelCh[0].x = T; break;
  case 1: pParam->initLevelCh[0].y = T; break;
  case 2: pParam->initLevelCh[1].x = T; break;
  case 3: pParam->initLevelCh[1].y = T; break;
  }
}

extern "C" FRONDAPI void SetSpaceParam(float space)
{
  param_t* pParam = detect->GetParam();

  pParam->ratioThres = space;
}

// return dynamic thresholds for both channel
extern "C" FRONDAPI void GetThreshold(float2_t* thresh)
{
  clean->GetThreaholds(thresh);
}

//----------------------------------------------------------------------------------//
/// <summary>
/// release resources
/// </summary>
void Cleanup()
{
  if (nullptr != clean)
  {
    delete clean;
    delete detect;
  }
}

////////////////////////////////////////

#ifdef _USRDLL

BOOL APIENTRY DllMain(HMODULE hModule,
  DWORD  ul_reason_for_call,
  LPVOID lpReserved
)
{
  switch (ul_reason_for_call)
  {
  case DLL_PROCESS_ATTACH:
  case DLL_THREAD_ATTACH:
  case DLL_THREAD_DETACH:
    break;
  case DLL_PROCESS_DETACH:
    Cleanup();
    break;
  }
  return TRUE;
}
#else
void __stdcall print_loc(float2_t newLoc)
{
  printf("%f, %f\n", newLoc.x, newLoc.y);
}

static int main(int argc, char** argv)
{
  int* adc = nullptr;
  InitAlgorithm(".\\", 0.f, print_loc);

  filename = _baseFolder + "\\Input\\adc.bin";
  size_t n = getFileSize(filename.c_str()) / sizeof(short2_t);
  adc = new int[n / 2];

  readBin(filename.c_str(), &adc[0], n * sizeof(short2_t));

  OnAdcData(&adc[0], n);

  ClearUp();
}
#endif

