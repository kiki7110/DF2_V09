#pragma once

#include <stdint.h>
#include <iostream>

//-----------------------------------------------------------//
#define SAFE_DELETE_OBJ(_pObj)  {\
  if (nullptr != (_pObj)) delete (_pObj); \
  (_pObj) = nullptr; \
}

#define SAFE_DELETE_ARRAY(_pArr)  {\
  if (nullptr != (_pArr)) delete [](_pArr); \
  (_pArr) = nullptr; \
}

#define DBL_PRECISION		0   // when 1 use double, ow float

#define NUM_MEASURES  6
#define CAL_SAMPLES 	500

#if DBL_PRECISION
	typedef double decimal_t;
	#define MATRIX	MatrixXd
	#define VECTOR	VectorXd
#else
	typedef float decimal_t;
	#define MATRIX	MatrixXf
	#define VECTOR	VectorXf
#endif

typedef uint16_t sample_t;

enum channel_e: uint8_t { CHN_0, CHN_1};

template <typename T> struct pair_t
{
	T x;
	T y;
	
	pair_t(): x(0), y(0) {}
	pair_t(T a, T b): x(a), y(b) {}	
	pair_t(const pair_t& src): x(src.x), y(src.y) {}
} __attribute__((packed));


typedef pair_t<uint8_t> byte2_t;
typedef pair_t<int16_t> short2_t;
typedef pair_t<uint16_t> ushort2_t;
typedef pair_t<float> float2_t;

typedef pair_t<sample_t> sample2_t;

struct float3_t{
  float x;
  float y;
  uint32_t z; //lock count

  float3_t() : x(0.0f), y(0.0f), z(0) { }
  float3_t(float a, float b, uint32_t c) : x(a), y(b), z(c) { }
  float3_t(const float3_t& src) { x = src.x; y = src.y; z = src.z;  }

} ;

typedef struct 
{
 uint32_t current1;
 uint32_t current2;
 uint32_t gain1;
 uint32_t gain2;
 uint32_t offset1;
 uint32_t offset2;
} test_param_t;

#define DFT_CUR 50 // default current
#define DFT_OFS 0  // default offset

#define MIN_SEPERATION		10
#define LASER_CURRENT_STEP			10

struct control_t
{
  decimal_t laserCurrent;
  decimal_t offset;
	
	control_t(decimal_t c = DFT_CUR, decimal_t o = DFT_OFS): laserCurrent(c), offset(o) {}
	control_t(const control_t& src): laserCurrent(src.laserCurrent), offset(src.offset) {}
	
  control_t& operator=(const control_t& other)
	{
		 this->laserCurrent = other.laserCurrent;
		 this->offset = other.offset;
		 return *this;
	}		
	friend std::ostream& operator<<(std::ostream& os, const control_t& obj) 
	{
		os << "Current = " << obj.laserCurrent <<". Offset = "<< obj.offset << std::endl;
     return os;
  }
};

struct level_t
{
  decimal_t dark;
  decimal_t bright;
	
	level_t(decimal_t d = 0, decimal_t b = 0) : dark(d), bright(b) {}
	level_t(const level_t& src) : dark(src.dark), bright(src.bright) {}
	level_t operator +(const level_t& other) const
	{
		return level_t(dark + other.dark, bright + other.bright);
	}
  level_t& operator=(const level_t& other)
	{
		 this->dark = other.dark;
		 this->bright = other.bright;
		 return *this;
	}		
	friend std::ostream& operator<<(std::ostream& os, const level_t& obj) 
	{
		os << "[Dark, Bright] = [" << obj.dark <<", "<< obj.bright << "]" << std::endl;
    return os;
  }
};

struct limit_t 
{
  decimal_t min;
  decimal_t max;
	
	limit_t(decimal_t m = 0, decimal_t M = 0) : min(m), max(M) {}
	limit_t(const limit_t& src) : min(src.min), max(src.max) {}

  limit_t& operator=(const limit_t& other)
	{
		 this->min = other.min;
		 this->max = other.max;
		 return *this;
	}		
	decimal_t limit(decimal_t v)
	{
		return fmax(min, fmin(max, v));
	}
	friend std::ostream& operator<<(std::ostream& os, const limit_t& obj) 
	{
		os << "[MIN, MAX] = [" << obj.min <<", "<< obj.max << "]" << std::endl;
    return os;
  }
};

struct calParam_t
{
  decimal_t nominalLaserScaleFactor;   // scale factor * laser prog value
  decimal_t nominalOutputOffset;       // when offset programmed to 0
  decimal_t nominalOffsetScaleFactor;  // scale factor * prog offset = output offset
  control_t initialProg;
  level_t initialTarget;
  level_t finalTarget;
  limit_t limit[2];                 // laserCurrent, offset
	
	friend std::ostream& operator<<(std::ostream& os, const calParam_t& obj) 
	{
		os << "InitialParameters:\n\tnominalLaserScaleFactor=" << obj.nominalLaserScaleFactor <<". nominalOutputOffset="<<obj.nominalOutputOffset<<". nominalOffsetScaleFactor=" << obj.nominalOffsetScaleFactor <<". nominalOutputOffset="<<obj.nominalOutputOffset<<std::endl
		<< "\tinitialProg "<<obj.initialProg<<". initialTarget "<<obj.initialTarget<<"\tfinalTarget "<< obj.finalTarget<<std::endl
		<< "\tCurrent limit "<<obj.limit[0]<<". Offset limit "<<obj.limit[1] <<std::endl;
    return os;
  }

};

struct cleanParam_t
{
	float Qadc;         			// input 1.5e-5
	float adcFs_KHz;    			// input 10
	float tmedian_ms;   			// input, 0 disables. 1
	float tfilter_ms;   			// input, 0 disables. 1
	ushort2_t initLevelCh[2]; // channel 0 initial level, [low high] [14784, 49075], [13235, 46541]
	float levelIirCoef;				// 0.9
	float levelClipFactor; 		// 1000
	
	cleanParam_t()
	{
	 Qadc = 1.5e-5;
	 adcFs_KHz = 10;
	 tmedian_ms = tfilter_ms = 1;   
	 initLevelCh[0].x =  initLevelCh[1].x = 15000;
	 initLevelCh[0].y =  initLevelCh[1].y = 45000;  
	 levelIirCoef = 0.9;
	 levelClipFactor = 1000;
	}
	cleanParam_t(cleanParam_t& a)
	{
	 Qadc = a.Qadc;
	 tmedian_ms = a.tmedian_ms;
	 tfilter_ms = a.tfilter_ms;  
	 initLevelCh[0] = a.initLevelCh[0];  
	 initLevelCh[1] = a.initLevelCh[1];  
	 levelIirCoef = a.levelIirCoef;
	 levelClipFactor = a.levelClipFactor;
	}
};

struct cleanState_t
{
	unsigned int *sort0;   // medianROS x 1
	unsigned int *sort1;   // medianROS x 1

	int medianROS;
	int medianCenterIndex;
	int medianInputCnt;
	int medianOutputCnt;

	float *filterCoef;     // filterROS x 1
	float2_t *filterData;  // filterROS x 1
	int filterHead;         // points to next available entry (for latest data)
	int filterTail;         // points to earliest data
	int filterROS;
	int filterCenterIndex;
	int filterInputCnt;
	int filterOutputCnt;

	float2_t levelCh[2];
	float2_t levelIirCh[2];
	float thresCh[2];
};

//-----------------  Detect types -------------------------------//
struct param_t
{
  float_t adcFs_KHz;					//25
  int32_t adcThreshold_0_1;  	//100
  int32_t adcThreshold_1_0;		//-100

  int32_t hiResEnable;				//0
  int32_t nBarcode1;					//519
  int32_t nBarcode2;					//1037

  int32_t nCodeSequence;			//519
  int32_t nCodeOut;						//508
  int32_t nmatch;							//18
  float_t ratioThres;					//3.667
  int32_t errorCorrect;				// 1
  int nLock;									//4
  int relOffset;							// 0
};

// From cleaning process
struct pre_state_t
{
  int inputCnt;

  int prevCh0Level;
  int prevCh1Level;

  int tCnt;
  int prevState;
  int prevDir;
  int prevPos;
  float prevPos2;

} ;

struct pre_cmd_t
{
  int timeCnt;
  int state;
  int dir;
  int cntInc;
  int tCnt;
  float cntInc2;
  int posIndex;
  float posIndex2;
} ;

struct relCmd_t
{
  int32_t timeCnt;
  int32_t state;
  int32_t dir;
  int32_t cntInc;
  int32_t tCnt;
  float_t cntInc2;
  int32_t posIndex;
  float_t posIndex2;
};

struct absCmd_t
{
  int32_t time;
  int32_t cmd;
  int32_t cellWidth;
  int32_t cellLevel;
  int32_t cellDir;
  int32_t pulseWidth;
  int32_t transitionTime;
  float_t R;
};

struct relState_t
{
  int32_t inputCnt;

  int32_t prevCh0Level;
  int32_t prevCh1Level;

  int32_t tCnt;
  int32_t prevState;
  int32_t prevDir;
  int32_t prevPos;
  float_t prevPos2;

  relCmd_t prevCmd;
};

struct  absState_t
{
  relCmd_t cmdHistory[4];
  int32_t nHistory;
  int32_t nOut;

  int32_t firstTransition;

  int32_t prevState;
  int32_t prevDir;
  int32_t prevTime;
  int32_t prevPulseWidthTime;
  int32_t pulseWidth;
  int32_t command;

  int prevPosition0;  // without error correction
  int prevPosition1;  // with error correction
  int lockCnt;        // without error correction
  int upDateCnt;      // without error correction
  int errCnt;         // number of error correction

};


void progCurrent(channel_e, uint16_t);
void progOffset(channel_e, uint8_t);
void progGain(channel_e, uint16_t);

