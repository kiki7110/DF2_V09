#include <string.h>
#include "stm32h7xx.h"
#include "frond.h"

//-------------- Assumes only take 8 bits data --------------------//
class otsu
{
public:
  otsu() {}
  ~otsu() {}

  int threshold(uint8_t *data, size_t len);
private:
  uint32_t _hist[256];
};
