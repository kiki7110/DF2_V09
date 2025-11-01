#pragma once

#include "stm32h7xx.h"
#include "Frond.h"


//------------------------------------------------------------------------//
// temperorily set target at 10dB difference the SNR of 2 levels
// only intend to accept 8/16bits integers
template<typename T>
class RunningStats
{
public:
  RunningStats() : _count(0), _mean(0.0f), _m2(0.0f) { }

  void update(T x)
  {
    _count++;
    decimal_t delta = x - _mean;
    _mean += delta / _count;
    _m2 += delta * (x - _mean);
  }
  int Count() const { return _count;}
  decimal_t Mean() const
  {
    return _mean;
  }

  decimal_t Variance() const
  {
    return (_count > 1) ? _m2 / (_count - 1) : 0.0f;
  }

  decimal_t StdDev() const
  {
    return std::sqrtf(Variance());
  }
  decimal_t SNR() const
  {
    return 20 * log10f(_mean / StdDev());
  }
	void reset()
	{
		_count = 0;
		_mean = _m2 = 0;
	}
private:
  int _count;
  decimal_t _mean;
  decimal_t _m2;
}; 




