#pragma once
#include "stm32h7xx_hal.h"

class cCrc16
{
private:
 static constexpr uint16_t Crc16LutL[] = 
 { 
  0x0000, 0xA2EB, 0xE73D, 0x45D6, 0x6C91, 0xCE7A, 0x8BAC, 0x2947, 0xD922, 0x7BC9, 0x3E1F, 0x9CF4, 0xB5B3, 0x1758, 0x528E, 0xF065
 };
 static constexpr uint16_t Crc16LutH[] = 
 { 
   0x0000, 0x10AF, 0x215E, 0x31F1, 0x42BC, 0x5213, 0x63E2, 0x734D, 0x8578, 0x95D7, 0xA426, 0xB489, 0xC7C4, 0xD76B, 0xE69A, 0xF635 
 };

public:
  static uint16_t calc(uint8_t *data, uint8_t length)
  {
    uint16_t crc = 0;
    while (length--)
    {
      uint8_t combo = (crc >> 8) ^ *data++;
      crc = (crc << 8) ^ Crc16LutL[combo & 0x0F] ^ Crc16LutH[combo >> 4];
    }
    return crc;
  }
};
