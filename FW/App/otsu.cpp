#include "otsu.h"

//-------------- Assumes only take 8 bits data --------------------//
int otsu::threshold(uint8_t* data, size_t len)
{
	memset(_hist, 0, 256 * sizeof(uint32_t));

	//create _hist
	int histmax = 0;
	for (int x = 0; x < len; x++) {
		_hist[data[x]]++;
	}

	decimal_t total = len;
	decimal_t tot = 0.0;
	decimal_t wb = 0.0;
	decimal_t wf = 0.0;
	decimal_t btot = 0.0;
	decimal_t max = 0.0;
	int t = 0;
 
	for (int x=0; x<256; x++)
	{
		tot += (decimal_t)(_hist[x] * x);
	}
	
	for (int x=0; x<256; x++)
	{
		wb += _hist[x];  // cubsum(hist)
		if (wb == 0)
		{
				continue;
		}
		wf = total - wb;
		if (wf == 0)
		{
				break;
		}

		btot += (decimal_t)(x * _hist[x]);  // cubsum(x * hist)

		decimal_t ub = btot / wb;
		decimal_t uf = (tot - btot) / wf;

		decimal_t variance = wb * wf * (ub - uf) * (ub - uf);
		if (variance > max)
		{
				max = variance;
				t = x;
		}
  }
  return t;
}
