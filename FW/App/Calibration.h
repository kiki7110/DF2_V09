#pragma once

#include "main.h"
#include "statistic.h"
#include "Frond.h"
#include "cmsis_os2.h"
#include "Eigen/dense"
#include "CQueueT.hpp"
#include "otsu.h"

#if DBL_PRECISION
	using Eigen::MatrixXd;
	using Eigen::VectorXd;
	typedef MatrixXd matrix_t;
	typedef VectorXd vector_t;
#else
	using Eigen::MatrixXf;
	using Eigen::VectorXf;
	typedef MatrixXf matrix_t;
	typedef VectorXf vector_t;
#endif

extern int otsu_threshold(uint8_t* data, size_t len);


//-------------------------------------------------------------------------//
typedef uint8_t cal_sample_t;

// forward declarations
struct cal_context;
struct cal_channel; 
class ChannelControl_t;

// session is one vector of samples from single channel
struct cal_session
{
	cal_channel* chn; // point to parent channel
  cal_session* next;
  
	control_t control;   //  setting
	level_t 	target;   // target bright/dark
 
  // data acquired with above current&offset
  cal_sample_t data[CAL_SAMPLES];

  //Calculated: attributes of bright & dark levels
  level_t mean;   // {dark, bright}
  level_t stddev;
  level_t snr;

  int thresh;    // threshold for segment
	int index;     // session index
};
typedef cal_session* session_ptr;

struct mqueue_t
{
	osSemaphoreId_t sem;
	CircularQueueT<session_ptr, 2 * NUM_MEASURES> queue;
	
	mqueue_t() : sem(nullptr) {}
  ~mqueue_t() 
	{
		 if (nullptr != sem)	
			 osSemaphoreDelete(sem);
	}
	void init()
	{
		 if (nullptr == sem)	
			 sem = osSemaphoreNew(NUM_MEASURES, 0, NULL);
		 queue.Reset();
	}
	void enqueue(session_ptr ps) 
	{ 
		queue.Enqueue(ps);
		osSemaphoreRelease(sem);
	}
	session_ptr wait(uint32_t time) 
	{
		session_ptr ptr = nullptr;
		if ((osSemaphoreAcquire(sem, time) == osOK))
			queue.Dequeue(ptr);
		return ptr;
	}
	void reset() 
	{ 
		queue.Reset();
		while (osOK == osSemaphoreRelease(sem)) osDelay(1);
	} 
};

// each channel has 3 sessions with different current & offset
struct cal_channel
{
	cal_session* cur_session;
	mqueue_t* queue;
	otsu      segmenter;
	control_t init_control;
	
  level_t   init_target; 
  level_t   final_target; 
	limit_t   current_limit;
	limit_t   offset_limit;
	
	// final gain and offset after 3 sessions
  control_t final_control;
	level_t*  final_level;
	
	cal_session session[NUM_MEASURES];
  
	uint32_t flag;   // Thread done indication
	channel_e id;
	bool done;    // satisfied with result, no longer iterating this channel
	
	cal_channel(mqueue_t* p, channel_e cid, uint32_t f) :cur_session(&session[0]), queue(p), segmenter()
		, init_control()
		, init_target(), final_target(), current_limit(), offset_limit()
		, final_control(), final_level(&session[0].mean), flag(f), id(cid), done(false)
	{
	}
	
};

#define CAL_STX	   				0xa5a5
#define CAL_FLAG_SUCCESS0  1
#define CAL_FLAG_SUCCESS1  2
#define CAL_FLAG_FINAL		 0x80

struct __attribute__((packed)) cal_data_t
{
	uint16_t  stx;
	uint8_t   iter;
	uint8_t   flag;
	control_t control[2];  // control_t, level_t are all decimals
	level_t   level[2];
	
	cal_data_t(): stx(CAL_STX), iter(0), flag(0) {}
};

union cal_result_t
{
	cal_result_t(): d() {}
	cal_data_t d;
	uint8_t ba[64];
		
	void reset()
	{
		d.iter = d.flag = 0;
	}
};

extern void calibrationCallback(); // called by ADC interrupt

#define FAST_CODE		__attribute__((section(".ITCM")))