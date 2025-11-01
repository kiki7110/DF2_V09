#include "stm32h7xx_hal.h"
#include "calibration.h"
#include <iostream>

using namespace std;

#define ULINKPRO			1   // need to borrow a better probe
#define NUM_CHN				2


// Thread flags
#define FLAG_T1				0x01u
#define FLAG_T2				0x02u
#define FLAG_EXIT			0x80u

#define CAL_THREAD_FLAGS  (FLAG_T1 | FLAG_T2 | FLAG_EXIT)
#define CAL_CHAN_FLAGS    (FLAG_T1 | FLAG_T2) 
#define ALL_DONE 			(chns[0].done  && chns[1].done )

// hardware handles
extern TIM_HandleTypeDef htim2;
extern ADC_HandleTypeDef hadc1, hadc2, hadc3;
extern __IO uint32_t adc_data; // DMA target
extern uint32_t sampleFreq;

mqueue_t msgq[NUM_CHN];
cal_channel chns[2] = {cal_channel(&msgq[0], CHN_0, FLAG_T1), cal_channel(&msgq[1], CHN_1, FLAG_T2)};

osThreadId_t thCal, thd[2];

extern "C" uint8_t CDC_Transmit_FS(uint8_t*, uint16_t);


static int idxData = 0;
static uint64_t stack0[2048], stack1[2048];
const osThreadAttr_t attr[2] = 
{
  { .stack_mem = &stack0[0], .stack_size = 2048 * sizeof(uint64_t) },
  { .stack_mem = &stack1[0], .stack_size = 2048 * sizeof(uint64_t) },
};
static void processCurrent(cal_channel* channel, cal_session* session);
static void processCurrentOffset0(cal_channel* channel);
static void processCurrentOffset(cal_channel* channel, int sessions);

static void calMainThread(void*);
static void processThread(void*);
decimal_t nominalLaserScaleFactor, nominalOffsetScaleFactor;

cal_result_t result;

Eigen::IOFormat OctaveFmt(Eigen::StreamPrecision, 0, ", ", ";\n", "", "", "[", "]");
std::string sep = "\n----------------------------------------\n";

// this is called before starting auto-cal
const osSemaphoreAttr_t semAttr[2] = { {.name = "ch0Sem"},   {.name = "ch1Sem"} };

void init_calibration(calParam_t* param)
{
	uint32_t flags = 0;

	result.reset();
	
	cout<<"----------------CAL Process ---------------------------------"<<endl;
//	cout<< "Start tick: " << osKernelGetTickCount() << endl; 
	nominalLaserScaleFactor = param->nominalLaserScaleFactor;
	nominalOffsetScaleFactor = param->nominalOffsetScaleFactor;
	
	// program initials to HW
	progCurrent(CHN_0, (uint16_t)param->initialProg.laserCurrent);
	progCurrent(CHN_1, (uint16_t)param->initialProg.laserCurrent);
	progOffset(CHN_0, (uint8_t)param->initialProg.offset);
	progOffset(CHN_1, (uint8_t)param->initialProg.offset);
	
	chns[0].init_control = chns[1].init_control = param->initialProg;
	chns[0].current_limit = chns[1].current_limit = param->limit[0];
	chns[0].offset_limit = chns[1].offset_limit = param->limit[1];
	chns[0].final_target = chns[1].final_target = param->finalTarget;
	
	chns[0].done = chns[1].done = false;
	for (int i = 0; i < NUM_MEASURES; i++)
	{
		chns[0].session[i].chn = &chns[0];
		chns[1].session[i].chn = &chns[1];
		chns[0].session[i].next = &chns[0].session[(i + 1) % NUM_MEASURES];
		chns[1].session[i].next = &chns[1].session[(i + 1) % NUM_MEASURES];
		chns[0].session[i].target = chns[1].session[i].target = param->finalTarget; 
		chns[0].session[i].index = chns[1].session[i].index = i;
		memset(&chns[0].session[i].data[0], 0, CAL_SAMPLES * sizeof(cal_sample_t));
		memset(&chns[1].session[i].data[0], 0, CAL_SAMPLES * sizeof(cal_sample_t));
	}
	chns[0].session[0].target = chns[1].session[0].target = param->initialTarget;
	chns[0].session[0].control = chns[1].session[0].control = param->initialProg;
	// lopp back
	chns[0].session[NUM_MEASURES-1].next = &chns[0].session[2];
	chns[1].session[NUM_MEASURES-1].next = &chns[1].session[2];

	msgq[0].sem = osSemaphoreNew(NUM_MEASURES, 0, &semAttr[0]);
	msgq[1].sem = osSemaphoreNew(NUM_MEASURES, 0, &semAttr[1]);

//	MODIFY_REG(ADC1->CFGR, ADC_CFGR_RES, ADC_RESOLUTION_8B);
//	MODIFY_REG(ADC2->CFGR, ADC_CFGR_RES, ADC_RESOLUTION_8B);

	thCal = osThreadNew(calMainThread, NULL, NULL);


} //init_calibration

void stop_calibration()
{
	osThreadState_t state ;
	state = osThreadGetState(thCal);	
	
	while (osThreadTerminated > state)
	{
		osThreadFlagsSet(thCal, FLAG_EXIT);
		osThreadResume(thCal);   // wake it up regardless of state
		osDelay(10); 
	
		state = osThreadGetState(thCal);	
	}
	osThreadTerminate(thCal);   // shall get an 'osErrorREsource' here, but don't care
}

void calMainThread(void* arg)
{
	uint32_t flags = 0, session = 0;
	
	cout << "Cal main thread" << endl;
  // just throw data to threads, they may skip if the channel is done
	
	thd[0] = osThreadNew(processThread, &chns[0], &attr[0]);
	thd[1] = osThreadNew(processThread, &chns[1], &attr[1]); // temporary, only do one channel
	
	// starts acquiring data
	HAL_ADC_Start(&hadc2);
	HAL_ADCEx_MultiModeStart_DMA(&hadc1, (uint32_t*)&adc_data, 1);
	HAL_TIM_Base_Start_IT(&htim2);

	while (session < 20) //session < NUM_MEASURES)  // probably need a limit on #iterations
	{
		uint32_t flag = osThreadFlagsWait(CAL_THREAD_FLAGS, osFlagsWaitAny, osWaitForever);
		
		// TODO set offset and current
		if (flag & FLAG_EXIT)
		{
			cout << "CAL aborted" << endl;
			cal_session* ps = nullptr;
			msgq[0].enqueue(ps);
			msgq[1].enqueue(ps);
			goto ExitCal;  // abort
		}
		flags |= flag;
		
		if (CAL_CHAN_FLAGS == (flags & CAL_CHAN_FLAGS))  // both channels set
		{
			CDC_Transmit_FS((uint8_t*)&result, 64);
			session++;
			if (ALL_DONE) //chns[0].done  && chns[1].done )
				goto ExitCal;
			else
				TIM2->CR1 |= TIM_CR1_CEN;        // start acquiring again
		}
	} // while (session < NUM_MEASURES)
	
ExitCal:	
	cout << "Cal main thread exit" << endl;
	osSemaphoreDelete(msgq[0].sem);
	osSemaphoreDelete(msgq[1].sem);

	HAL_TIM_Base_Stop_IT(&htim2);
	HAL_ADCEx_MultiModeStop_DMA(&hadc1);
	HAL_ADC_Start(&hadc2);

	// restore sampling rate
	TIM2->ARR = (1000000 / sampleFreq) - 1;;
	TIM2->CNT = 0;
	TIM2->SR = 0;

//	ADC12_Init(ADC_16BIT);
	
	result.d.flag |= CAL_FLAG_FINAL;
	osDelay(10);
	CDC_Transmit_FS((uint8_t*)&result, 64);

//	MODIFY_REG(ADC1->CFGR, ADC_CFGR_RES, ADC_RESOLUTION_16B);
//	MODIFY_REG(ADC2->CFGR, ADC_CFGR_RES, ADC_RESOLUTION_16B);

	osThreadExit();
} //calMainThread

// There will be 2 instances of this thread, 1 for each channel
void processThread(void* arg)
{
  //uint32_t session = 0;
	cal_channel* chn = (cal_channel*) arg;
	//osMessageQueueId_t queue = (osMessageQueueId_t)arg;
	mqueue_t* pQueue = chn->queue;
	cal_session* ps = nullptr;
	uint32_t id = (uint32_t)chn->id;

	RunningStats<uint8_t> statBright, statDark; // one for high level, and one for low level
	
	bool done = false;
	
	while (!done)
	{
		// no more processing if we receive a nullptr
		ps = pQueue->wait(osWaitForever);
		if (nullptr == ps)
		{
			cout << "Abort" << endl;
			break;
		}
//		chn = ps->chn;
		
		uint8_t* pdata = ps->data;  // one vector of measurement, 1000 samples

		// find segmentation threshold.  what if data is not bi-modal? how to tell?
		int T = ps->thresh = chn->segmenter.threshold(pdata, CAL_SAMPLES);  
		
		// update statistics
		for (int j = 0; j < CAL_SAMPLES; j++)
		{ 
			uint8_t temp = pdata[j];
			if (temp >= T)
				statBright.update(temp);
			else
				statDark.update(temp);
		}
		// level_t {dark, bright}
		ps->mean = {statDark.Mean(), statBright.Mean()};
		ps->stddev = { statDark.StdDev(), statBright.StdDev()};
		ps->snr = {statDark.SNR(), statBright.SNR()};  // log(M/std)
		chn->final_level = &ps->mean;
		
		// keep result & settings
		result.d.control[chn->id] = ps->control;
		result.d.level[chn->id] = ps->mean;

		
		
#if ULINKPRO // need a better probe
		if (!chn->done)
		{
			cout << "\n***********CH "<< id <<" Iter "<<ps->index<<" ***************" <<endl;
			cout << id << " Target " << ps->target << endl;
			cout << id << " Control " << ps->control << endl;
			cout << id << " Thresh = " << T << endl;
			cout << id << " Mean levels "<< ps->mean << endl;
			cout << id << " Stddev "<< ps->stddev <<endl;
		}
#endif
		if ((ps->index == 0) && (ps->mean.bright < (ps->mean.dark + MIN_SEPERATION))) // not enough seperation initially
		{
			ps->control.laserCurrent += LASER_CURRENT_STEP;
			progCurrent(chn->id, (uint16_t)ps->control.laserCurrent);
		}
		else
		{
			done = ((ps->mean.dark < chn->final_target.dark) && (ps->mean.bright > chn->final_target.bright));
		
			if (done) // no need to go further
			{
				result.d.flag |= (CAL_FLAG_SUCCESS0 << chn->id);
				cout << "CH " << id << " Done" << endl;
				cout << ps->control << endl;
				chn->done = true;

				chn->final_control = ps->control;
			}
			else
			{
				switch (ps->index)
				{
					case 0:
						processCurrent(chn, ps); 
					break;
					case 1:
						processCurrentOffset0(chn); 
					break;
					default:	
//						if ((ps != nullptr)) // && (ps->index < NUM_MEASURES)) // later measurement change both
//						{
							processCurrentOffset(chn, ps->index+1); 
//						}
//						else  // last one
//						{
//							chn->final_control = ps->control;
//							done = true;
//						}
						break;
				} // switch
			} // else
			chn->cur_session = ps->next;   

		}
		// reset statistics for next measurement
		statBright.reset();
		statDark.reset();
		
		CDC_Transmit_FS((uint8_t*)&result, 64);

		osThreadFlagsSet(thCal, chn->flag); // tell main thread to start next measurement
		
	}	// while (!done)
	cout << "process thread " << id << " exit." << endl;
	osThreadExit();
} //processThread


// only called for 1st two measurements
void processCurrent(cal_channel* chn, cal_session* ps)
{
  decimal_t dTarget = ps->target.bright -  ps->target.dark;
  decimal_t dMeasure = (ps->mean.bright - ps->mean.dark) / ps->control.laserCurrent;
	uint8_t id = (uint8_t)chn->id;
    
	// set up for next measurement
	cal_session* psNext = ps->next;
  psNext->control.laserCurrent = chn->current_limit.limit(dTarget / dMeasure);

	// 'progCurrent' include a 10ms delay for laser to stablize
	progCurrent(chn->id,  (uint16_t)psNext->control.laserCurrent);
	
	// set up target for next measurement
	psNext->target.bright = (ps->target.bright + chn->final_target.bright) / 2;
	psNext->target.dark   = (ps->target.dark   + chn->final_target.dark) / 2;
}

void processCurrentOffset0(cal_channel* chn) // 'num_sesson' >= 3
{
	cal_session* ps;
	MATRIX M(4, 3), M1(2, 2);
	VECTOR v(4), v1(2);
	
	for (int i = 0; i < 2; i++)
	{
		ps = &chn->session[i];
		M(i, 0) =  ps->control.laserCurrent;
		M(i, 1) =  0;
		M(i, 2) =  1;
		
		M(i+2, 0) = 0;
		M(i+2, 1) = ps->control.laserCurrent;
		M(i+2, 2) = 1;
		
		v(i, 0) = ps->mean.bright; //[bright(n, 1); dark(n, 1)]
		v(i + 2, 0) = ps->mean.dark;
	}
	
	// least squre solver
	//auto r = (M.transpose() * M).ldlt().solve(M.transpose() * v)
	
	// QR decompose
	//auto r = M.colPivHouseholderQr().solve(v);
	
	//small matrix SVD
	Eigen::JacobiSVD<Eigen::MATRIX> svd(M, Eigen::ComputeThinU | Eigen::ComputeThinV);
	
	Eigen::VECTOR r =	svd.solve(v);   // r is a vector (xb, xd, g, k)
	
	// 2nd part
	M1(0, 0) = r(0); M1(0, 1) = nominalOffsetScaleFactor;  // Xb, Goff
	M1(1, 0) = r(1); M1(1, 1) = nominalOffsetScaleFactor; // Xd, Goff
	
	// use next session's expections
	v1(0) = ps->target.bright - r(2);
	v1(1) = ps->target.dark - r(2);

//#if ULINKPRO // need a better probe
//	if (chn->id == CHN_0)
//	{
//		cout << "M: " << M.format(OctaveFmt) << sep;
//		cout << "B: " << v.format(OctaveFmt) << sep;
//		cout << "Solution 1"<< r.format(OctaveFmt) << sep;
//		cout << "M1: " << M1.format(OctaveFmt) << sep;
//		cout << "B1" << v1.format(OctaveFmt) << sep;
//	}
//	#endif
	Eigen::JacobiSVD<Eigen::MATRIX> svd1(M1, Eigen::ComputeThinU | Eigen::ComputeThinV);
	
	Eigen::VECTOR r1 =	svd1.solve(v1);   // r is a vector (xb, xd, g, k)

	//auto r1 = (M1.transpose() * M1).ldlt().solve(M1.transpose() * v1); 
  //Eigen::VECTOR r1 = M1.colPivHouseholderQr().solve(v1);

//#if ULINKPRO // need a better probe
//	if (chn->id == CHN_0)
//		cout << "Solution 2: "<< r1.format(OctaveFmt) << sep;
//#endif

	decimal_t cur = chn->current_limit.limit(r1(0));
	decimal_t ofs = chn->offset_limit.limit(r1(1));
	
	ps = ps->next;
	ps->control.laserCurrent = cur;
	ps->control.offset = ofs;

	progCurrent(chn->id,  (uint16_t)cur);
	progOffset(chn->id,  (uint8_t)ofs);
	
#if ULINKPRO // need a better probe
//	if (chn->id == CHN_0)
//		cout << "CH " << chn->id << "Next settings "<<ps->control << endl;
#endif
								 
}	//process1							 

void processCurrentOffset(cal_channel* chn, int num_session) // 'num_sesson' >= 3
{
	cal_session* ps;
	
	MATRIX M(2 * num_session, 4), M1(2, 2);
	VECTOR v(2 * num_session), v1(2);
	
	for (int i = 0; i < num_session; i++)
	{
		ps = &chn->session[i];
		M(i, 0) =  ps->control.laserCurrent;
		M(i, 1) =  0;
		M(i, 2) =  ps->control.offset;  //  0 for 1st 3 iterations
		M(i, 3) =  1;
		
		M(i + num_session, 0) = 0;
		M(i + num_session, 1) = ps->control.laserCurrent;
		M(i + num_session, 2) = ps->control.offset;
		M(i + num_session, 3) = 1;
		
		v(i, 0) = ps->mean.bright; //[bright(n, 1); dark(n, 1)]
		v(i + num_session, 0) = ps->mean.dark;
	}
	
	// least squre solver
	//auto r = (M.transpose() * M).ldlt().solve(M.transpose() * v)
	
	// QR decompose
	//auto r = M.colPivHouseholderQr().solve(v);
	
	//small matrix SVD
	Eigen::JacobiSVD<Eigen::MATRIX> svd(M, Eigen::ComputeThinU | Eigen::ComputeThinV);
	
	Eigen::VECTOR r =	svd.solve(v);   // r is a vector (xb, xd, g, k)
	
	if (num_session < 3) r(2) = nominalOffsetScaleFactor;
	
	// 2nd part
	M1(0, 0) = r(0); M1(0, 1) = r(2); // Xb, Goff
	M1(1, 0) = r(1); M1(1, 1) = r(2); // Xd, Goff
	
	// use next session's expections
	v1(0) = ps->target.bright - r(3);
	v1(1) = ps->target.dark - r(3);

#if ULINKPRO // need a better probe
//	if (chn->id == CHN_0)
//	{
//		cout << "M: " << M.format(OctaveFmt) << sep;
//		cout << "B: " << v.format(OctaveFmt) << sep;
//		cout << "M1: " << M1.format(OctaveFmt) << sep;
//		cout << "B1" << v1.format(OctaveFmt) << sep;
//	}
#endif

	//auto r1 = (M1.transpose() * M1).ldlt().solve(M1.transpose() * v1);
  //Eigen::VECTOR r1 = M1.colPivHouseholderQr().solve(v1);
	Eigen::JacobiSVD<Eigen::MATRIX> svd1(M1, Eigen::ComputeThinU | Eigen::ComputeThinV);
	
	Eigen::VECTOR r1 =	svd1.solve(v1);   // r is a vector (xb, xd, g, k)

	//auto r1 = (M1.transpose() * M1).ldlt().solve(M1.transpose() * v1); 
  //Eigen::VECTOR r1 = M1.colPivHouseholderQr().solve(v1);

#if ULINKPRO // need a better probe
//	if (chn->id == CHN_0)
//		cout << "Solution 2: "<< r1.format(OctaveFmt) << sep;
#endif

	decimal_t cur = chn->current_limit.limit(r1(0));
	decimal_t ofs = chn->offset_limit.limit(r1(1));
	
	progCurrent(chn->id,  (uint16_t)cur);
	progOffset(chn->id,  (uint8_t)ofs);
	
	// update target for next measurement
	cal_session* psNext = ps->next;
	if ( (nullptr != psNext)) // && (nullptr != psNext->next))   // don not change the final_target
	{
		psNext->control.laserCurrent = cur;
		psNext->control.offset = ofs;
#if ULINKPRO // need a better probe
//	if (chn->id == CHN_0)
//		cout << "Next settings "<<psNext->control << endl;
#endif
	}
								 
}	//process2							 


/*-------- ISR callback, every sample pair from ADC -----------------------------------*/
//static uint16_t data_mask = 0x00ff;
void calibrationCallback(ushort2_t sample)
{
	cal_session* pS0 = chns[0].cur_session;
	cal_session* pS1 = chns[1].cur_session;
	
	// only use 8 bit data, left aligned
	pS0->data[idxData] = (cal_sample_t)(sample.x  >> 8);
	pS1->data[idxData] = (cal_sample_t)(sample.y  >> 8);  // duplicate data //(uint8_t)(adc_data[1] >> 8);
	
  if (++idxData == CAL_SAMPLES)
	{
		TIM2->CR1 &= ~TIM_CR1_CEN;	 // STOP. Wait until current & gain adjust
		
		idxData = 0;
		
		if (!chns[0].done)
			msgq[0].enqueue(pS0);
		
		if (!chns[1].done)
			msgq[1].enqueue(pS1);
	}
}
