#pragma once
#include <cstdint>
#define _USE_MATH_DEFINES
#include <math.h>
#include <string>
#include "FrondTypes.h"

//using namespace std;



void dumpParam(param_t* p);
void dumpCleanParam(cleanParam_t* p);
long getFileSize(const char* filename);
void PreparePath(string& str);

// 'pt' cannot be NULL!
template <typename T> void readStruct(const char* filename, T* pt)
{
  FILE* fp = nullptr;
  fopen_s(&fp, filename, "rb");
  fread(pt, sizeof(T), 1, fp);
  fclose(fp);

}

template <typename T> void writeStruct(const char* filename, T* pt)
{
  FILE* fp = nullptr;

  try
  {
    fopen_s(&fp, filename, "wb");
    fwrite(pt, sizeof(T), 1, fp);
    fclose(fp);
  }
  catch (...)
  {

  }
}


// 'ppt' is allocated here, since length is unknown
// Caller SHALL free it !!!  
// Returns #element of the array. Maybe better to use a std container
template <typename T> size_t readArray(const char* filename, T** ppt)
{
  FILE* fp = nullptr;
  size_t n = 0;

  try 
  {
    fopen_s(&fp, filename, "rb");
    n = getFileSize(filename) / sizeof(T);

    T* buf = new T[n];

    fread(buf, sizeof(T), n, fp);
    *ppt = buf;
    fclose(fp);
  }
  catch (...) {}
  return n;   // #element of the array
}

