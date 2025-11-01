#include <stdio.h>
#include "utility.h"
#include <string.h>
#include <iostream>
#include <sys/stat.h>

void dumpParam(param_t* p)
{
  cout << "Parameters:" << endl;
  cout << "\tadcFs_KHz = " << p->adcFs_KHz << endl;
  cout << "\tadcThreshold_0_1 = " << p->adcThreshold_0_1 << endl;
  cout << "\tadcThreshold_1_0 = " << p->adcThreshold_1_0 << endl;
  cout << "\thiResEnable = " << p->hiResEnable << endl;
  cout << "\tnBarcode1 = " << p->nBarcode1 << endl;
  cout << "\tnBarcode2 = " << p->nBarcode2 << endl;
  cout << "\tnCodeSequence =" << p->nCodeSequence << endl;
  cout << "\tnCodeOut = " << p->nCodeOut << endl;
  cout << "\tnmatch = " << p->nmatch << endl;
  cout << "\tratioThres = " << p->ratioThres << endl;
  cout << "\terrorCorrect = " << p->errorCorrect << endl;

}

void dumpCleanParam(cleanParam_t* p)
{
  cout << "Clean Parameters:" << endl;
  cout << "\tQadc = " << p->Qadc << endl;
  cout << "\tadcFs_KHz = " << p->adcFs_KHz << endl;
  cout << "\tmedian_ms = " << p->tmedian_ms << endl;
  cout << "\tfilter_ms = " << p->tfilter_ms << endl;
  cout << "\tinitLevelCh[0] = {" << p->initLevelCh[0].x << ", " << p->initLevelCh[0].y << "}" << endl;
  cout << "\tinitLevelCh[1] = {" << p->initLevelCh[1].x << ", " << p->initLevelCh[1].y << "}" << endl;
  cout << "\tlevelIirCoef = " << p->levelIirCoef << endl;
  cout << "\tlevelClipFactor = " << p->levelClipFactor << endl;

}

long getFileSize(const char* filename)
{
  struct stat stat_buf;
  int rc = stat(filename, &stat_buf);

  return rc == 0 ? stat_buf.st_size : -1;
}
//
//long fdGetFileSize(int fd)
//{
//  struct stat stat_buf;
//  int rc = fstat(fd, &stat_buf);
//
//  return rc == 0 ? stat_buf.st_size : -1;
//}
//
//void writeBinFloat(const char* filename, float* data, int ndata)
//{
//  FILE* fp = nullptr;
//  fopen_s(&fp, filename, "wb");
//  fwrite(data, sizeof(float), ndata, fp);
//  fclose(fp);
//
//  return;
//}
//
//void writeBinInt(const char* filename, unsigned int* data, int ndata)
//{
//  FILE* fp = nullptr;
//  fopen_s(&fp, filename, "wb");
//  fwrite(data, sizeof(unsigned int), ndata, fp);
//  fclose(fp);
//
//  return;
//}
//
//int readBinFloat(const char* filename, float* data, int N)
//{
//
//  FILE* fp = nullptr;
//  fopen_s(&fp, filename, "rb");
//  fread(data, sizeof(float), N, fp);
//  fclose(fp);
//
//  return(N);
//}
//
//int readBinInt(const char* filename, unsigned int* data, int N)
//{
//
//  FILE* fp = nullptr;
//  fopen_s(&fp, filename, "rb");
//  fread(data, sizeof(unsigned int), N, fp);
//  fclose(fp);
//
//  return(N);
//}

void PreparePath(string& str)
{
  for (int i = 0; i < str.length(); ++i)
  {
    if (str[i] == '\\')
      str[i] = '/';
  }

  if (str[str.length() - 1] != '/')
    str += "/";
}
