/*=================================================================
 *
 *		[CLEAN_OUT, TIMESTAMP_OUT] = testAlg1(ADC_DATA, IN_PARAM_STRUCT)
 *
 *=================================================================*/
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <queue>
#include <string>
#include <iostream>



#include "mex.h"


#include "utility.h"
#include "process.h"

using namespace std;

/* input arguments */

#define ADC_DATA prhs[0]
#define IN_PARAM_STRUCT prhs[1]

/* output arguments */

#define CLEAN_OUT plhs[0]
#define TIMESTAMP_OUT plhs[1]

#define FILENAME_MAX_LENGTH 255

/* globals */

cleanParam_t g_cleanParam;      // input parameters
cleanState_t g_cleanState;      // state parameters

void initClean(cleanParam_t * p_param, cleanState_t * p_state) 
{
    int nMedian = p_param->tmedian_ms * p_param->adcFs_KHz;   
    nMedian = (nMedian >> 1);

    p_state->medianCenterIndex = nMedian; // index start from 0
    p_state->medianROS = (nMedian << 1) + 1;  // odd

    p_state->medianInputCnt = 0;
    p_state->medianOutputCnt = 0;

    p_state->sort0 = NULL;   // nMedian x 1
    p_state->sort1 = NULL;   // nMedian x 1

    int nFilter = p_param->tfilter_ms * p_param->adcFs_KHz;   
    nFilter = (nFilter >> 1);

    p_state->filterCenterIndex = nFilter;
    p_state->filterROS = (nFilter << 1) + 1;  // odd

    p_state->filterInputCnt = 0;
    p_state->filterOutputCnt = 0;

    p_state->filterCoef = NULL;   // nFilter x 1

    p_state->filterData = NULL;   // nFilter x 1
    p_state->filterHead = 0;      // points to next available entry (for latest data)
    p_state->filterTail = 0;      // points to earliest data

    for (int k = 0; k < 2; k++) {
        p_state->levelCh[k].x = (float)(p_param->initLevelCh[k].x) * p_param->Qadc;
        p_state->levelCh[k].y = (float)(p_param->initLevelCh[k].y) * p_param->Qadc;

        p_state->levelIirCh[k].x = p_state->levelCh[k].x;
        p_state->levelIirCh[k].y = p_state->levelCh[k].y;

        p_state->thresCh[k] = (p_state->levelCh[k].x + p_state->levelCh[k].y) * 0.5f;
    }

}

void initCoef(cleanState_t * p_state) 
{
    float delta = 2.0f * PI / (float)(p_state->filterROS);
    float xarg = - ((float)p_state->filterCenterIndex) * delta;
    float xsum = 0;
    for (int k = 0; k < p_state->filterROS; k++) {
        p_state->filterCoef[k] = 0.5f + 0.5f * cosf(xarg);
        xarg += delta;
        xsum += p_state->filterCoef[k];
    }
    for (int k = 0; k < p_state->filterROS; k++) {
        p_state->filterCoef[k] =p_state->filterCoef[k] / xsum;
        
    }
}


void cleanProcess0(std::queue<ushort2_t> * adcQueue, std::queue<ushort2_t> * medianQueue, cleanState_t * p_state) 
{
    if (adcQueue->empty()) {
        return;
    }
    
    ushort2_t xn = adcQueue->front();

    adcQueue->pop();

    int inCnt = p_state->medianInputCnt;

    if (inCnt < p_state->medianROS) {
        p_state->sort0[inCnt] = (xn.x << 16) | inCnt;
        p_state->sort1[inCnt] = (xn.y << 16) | inCnt;
        p_state->medianInputCnt += 1;
    } else {
        ushort2_t yn;
        insertionSort(p_state->sort0, p_state->medianROS);
        insertionSort(p_state->sort1, p_state->medianROS);

        yn.x = p_state->sort0[p_state->medianCenterIndex] >> 16;
        yn.y = p_state->sort1[p_state->medianCenterIndex] >> 16;

        medianQueue->push(yn);
        p_state->medianOutputCnt += 1;

        insertSample(p_state->sort0, p_state->medianROS, xn.x);
        insertSample(p_state->sort1, p_state->medianROS, xn.y);
        p_state->medianInputCnt += 1;
    }
}

void cleanProcess1(std::queue<ushort2_t> * medianQueue, std::queue<float2_t> * filterQueue, cleanParam_t * p_param, cleanState_t * p_state) 
{
    if (medianQueue->empty()) {
        return;
    }

    ushort2_t xn = medianQueue->front();
    float2_t zn;
    zn.x = xn.x * p_param->Qadc;
    zn.y = xn.y * p_param->Qadc;

    medianQueue->pop();

    int inCnt = p_state->filterInputCnt;

    if (inCnt < p_state->filterROS) {
        p_state->filterData[p_state->filterHead] = zn;
        p_state->filterInputCnt += 1;
        p_state->filterHead += 1;
        p_state->filterHead = (p_state->filterHead == p_state->filterROS) ? 0 : p_state->filterHead;
    } else {
        float2_t xsum;
        xsum.x = 0;
        xsum.y = 0;
        int ptr = p_state->filterTail;
        for (int k=0; k < p_state->filterROS; k++) {
            float coef = p_state->filterCoef[k];
            float2_t an = p_state->filterData[ptr];
            xsum.x += an.x * coef;
            xsum.y += an.y * coef;
            ptr += 1;
            ptr = (ptr == p_state->filterROS) ? 0 : ptr;
        }

        filterQueue->push(xsum);
        p_state->filterOutputCnt += 1;

        ptr = p_state->filterTail + 1;
        p_state->filterTail = (ptr == p_state->filterROS) ? 0 : ptr;

        p_state->filterData[p_state->filterHead] = zn;
        p_state->filterInputCnt += 1;
        p_state->filterHead += 1;
        p_state->filterHead = (p_state->filterHead == p_state->filterROS) ? 0 : p_state->filterHead;

    }
}

void cleanProcess2(std::queue<float2_t> * filterQueue, std::queue<short2_t> * clipQueue, cleanParam_t * p_param, cleanState_t * p_state) 
{
    if (filterQueue->empty()) {
        return;
    }

    float2_t xn = filterQueue->front();
   
    filterQueue->pop();

    float arg[2];

    for (int kch = 0; kch < 2; kch++) {

        float xd = (kch == 0) ? xn.x : xn.y;

        
        if (xd < p_state->thresCh[kch]) {     // ch kch is low
            p_state->levelIirCh[kch].x = p_param->levelIirCoef * p_state->levelIirCh[kch].x + (1 - p_param->levelIirCoef) * xd;
        } else {                                // ch kch is high
            p_state->levelIirCh[kch].y = p_param->levelIirCoef * p_state->levelIirCh[kch].y + (1 - p_param->levelIirCoef) * xd;
        }
        p_state->thresCh[kch] = 0.5f * (p_state->levelIirCh[kch].x + p_state->levelIirCh[kch].y);

        arg[kch] = xd - p_state->thresCh[kch];
    }

    xn.x = 2.0f / (1.0f + expf(-p_param->levelClipFactor * arg[0])) - 1.0f;
    xn.y = 2.0f / (1.0f + expf(-p_param->levelClipFactor * arg[1])) - 1.0f;

    short2_t yn;

    yn.x = (short)(xn.x * 32000);
    yn.y = (short)(xn.y * 32000);

    clipQueue->push(yn); 
}


void mexFunction(int nlhs, mxArray* plhs[], int nrhs, const mxArray* prhs[])

/*
    mex -R2018a testAlg1b.cpp utility.cpp 

    testAlg1b()

    uint32[Nin x 1] 
    uint32[Nstruct]

    float2[Nout] 
    uint32[Nout]              
    

    ADC_DATA(:,1) = channel 0
    ADC_DATA(:,2) = channel 1

    IN_PARAM_STRUCT : either 32-bit floats or 32-bit integers

    CLEAN_OUT.x = channel 0
    CLEAN_OUT.y = channel 1
    TIMESTAMP_CNT = time
*/

{
    std::string filename;
	int nData;
    long nFileSize;

    /* ***************** INPUT FROM FILES ***************** */

    filename.assign("adc.bin");
    nFileSize = getFileSize(filename.c_str());
    nData = nFileSize / sizeof(ushort2_t);

    ushort2_t * p_adc = (ushort2_t *)malloc(nFileSize);

    readBinInt(filename.c_str(), (unsigned int *)p_adc, nData);

    int nAdc = nFileSize / sizeof(ushort2_t);

    filename.assign("param.bin");
    nFileSize = getFileSize(filename.c_str());
    nData = nFileSize / sizeof(int);

    cleanParam_t * p_cleanParam = (cleanParam_t *)malloc(nFileSize);

    readBinInt(filename.c_str(), (unsigned int *)p_cleanParam, nData);

    /* ***************** INITIALIZE ***************** */

    queue<ushort2_t> adcQueue;
    queue<ushort2_t> medianQueue;
    queue<float2_t> filterQueue;
    queue<short2_t> clipQueue;

    cleanState_t * p_cleanState = &g_cleanState;

    dumpCleanParam(p_cleanParam); 

    initClean(p_cleanParam, p_cleanState);

    int sortSize_byte = p_cleanState->medianROS * sizeof(unsigned int);
    p_cleanState->sort0 = (unsigned int *)malloc( sortSize_byte ); // packed (value,index)
    p_cleanState->sort1 = (unsigned int *)malloc( sortSize_byte ); // packed (value,index)

    p_cleanState->filterCoef = (float *)malloc( p_cleanState->filterROS * sizeof(float) );          // filter coefficients
    p_cleanState->filterData = (float2_t *)malloc( p_cleanState->filterROS * sizeof(float2_t) );    // filter ROS

    initCoef(p_cleanState);

    /* ***************** FILL ADC QUEUE ***************** */
 
    for (int k=0; k < nAdc; k++) { 
        adcQueue.push(p_adc[k]);
    }

    /* ***************** MAIN ROUTINE >>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>> */

    int kcnt = 0;
    while (!adcQueue.empty() && kcnt < MAX_TIME_COUNT) {

        cleanProcess0(&adcQueue, &medianQueue, p_cleanState);
        cleanProcess1(&medianQueue, &filterQueue, p_cleanParam, p_cleanState);
        cleanProcess2(&filterQueue, &clipQueue,   p_cleanParam, p_cleanState);

        kcnt++;
    }

    /* <<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<< MAIN ROUTINE ***************** */

    /* ***************** OUTPUT TO FILES ***************** */

    int nOut = clipQueue.size();

    short2_t * p_cleanOutput = (short2_t *)malloc(nOut * sizeof(short2_t));

    int k=0;
    while (!clipQueue.empty()) {
        p_cleanOutput[k] = clipQueue.front();
        k++;
        clipQueue.pop();
    }

    unsigned int * p_timestamp = (unsigned int *)malloc(nOut * sizeof(uint32_t));

    for (int k = 0; k < nOut; k++) {
        p_timestamp[k] = k + (p_cleanState->medianCenterIndex + 1) + (p_cleanState->filterCenterIndex + 1);
    }

    // write to output file
    filename.assign("cleanOut.bin");
    nData = nOut;
	writeBinInt(filename.c_str(), (unsigned int *)p_cleanOutput, nData);

    filename.assign("cleanTime.bin");
    nData = nOut;
	writeBinInt(filename.c_str(), (unsigned int *)p_timestamp, nData);

    /* ***************** TERMINATE ***************** */

    free(p_cleanOutput);
    free(p_timestamp);
    free(p_cleanState->sort0);
    free(p_cleanState->sort1);
    free(p_cleanState->filterCoef);    
    free(p_cleanState->filterData);   


    

    return;
}





