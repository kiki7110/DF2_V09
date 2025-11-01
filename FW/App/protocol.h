#pragma once

#include <stdbool.h>
#include <string.h>
#include <cmsis_os2.h>
#include "Frond.h"
#include "SignalSlotT.hpp"

#pragma pack(1)

#define NUM_OF_PACKETS      4
#define SAMPLES_PER_PACKET  512

// Thread flags for main thread - Button, USB RX message (every line)
#define THREAD_FLAG_RXMSG     1
#define THREAD_FLAG_BUTTON    2
#define THREAD_FLAG_QUIT      8


#define SYNC      		0xa5
#define MAX_PAYLOAD_LEN  60
enum CmdCode_e : uint8_t
{
  CMD_STATE = 0x51,  // bool
  CMD_RATE  = 0x52,  // uint32 (kHz)
  CMD_SWAP  = 0x53,  // bool
  CMD_LASER = 0x54,  // bool
  CMD_CURR  = 0x55,  // u16, u8 (value, chn)
  CMD_GAIN  = 0x56,  // u16, u8 (value, chn)
  CMD_OFFSET = 0x57,  // u8, u8 (value, chn)
  CMD_SCRIPT = 0x58,  // script_line
  CMD_MODE  = 0x59,  // bool
  CMD_MUX   = 0x5a,  // u8 (0-3)
  CMD_PGA   = 0x5b,  // u8, 88 (value, chn)
  CMD_AUTO  = 0x5c,  // cal_patam
  CMD_CANCEL = 0x5d,  // abort auto CAL
	CMD_SWITCH = 0x5e,  // data switch 0 = raw, 1 = clean, 2 = detection (reserved)
	CMD_CLEANPARAM = 0x5f,   // data switch 0 = raw, 1 = clean, 2 = detection (reserved)
	CMD_DETECTPARAM = 0x60,
	CMD_INVALID_GUARD
};
#define IS_CMD(_c_)  ( ((_c_) >= CMD_STATE) && ((_c_) < CMD_INVALID_GUARD))

// command packet
#define SYNC_PATTERN			0xa5
#define OFF_SYNC		0
#define OFF_CODE		1
#define OFF_ZERO		2
#define OFF_LEN			3
#define OFF_DATA		4
typedef struct
{
  uint8_t   sync;
  CmdCode_e code;
  uint8_t zero;   // always 0
  uint8_t len;    // #of bytes in 'data'
  uint8_t data[MAX_PAYLOAD_LEN];
} CmdPacket_t;
#define IS_SYNC(_p_)  (_p_->Sync == SYNC_PATTERN)
#define IS_ZERO(_p_)  (_p_->zero == 0)
#define IS_LEN(_p_)   (_p_->len <= MAX_PAYLOAD_LEN)

#define IS_CMD_PACKET(_p_)  (IS_SYNC(_p) && IS_ZERO(_p_) && IS_CMD(_p_) && IS_LEN(_p_))

typedef struct
{
  uint16_t value;
  channel_e  chn;
} CurrentCmd_t, GainCmd_t;

typedef struct
{
  uint8_t value;
  channel_e  chn;
} OffsetCmd_t;

typedef struct
{
  uint16_t current0;
  uint16_t current1;
  uint16_t gain0;
  uint16_t gain1;
  uint8_t  offset0;
  uint8_t  offset1;
} ScriptCmd_t;

typedef struct
{
  uint8_t value;
  channel_e  chn;
} PgaCmd_t;

typedef struct
{
  decimal_t nominalLaserScaleFactor;   // scale factor * laser prog value
  decimal_t nominalOutputOffset;       // when offset programmed to 0
  decimal_t nominalOffsetScaleFactor;  // scale factor * prog offset = output offset
  decimal_t initialCurrentProg;
  decimal_t initialCurrentOffset;

  decimal_t initialTargetDark;
  decimal_t initialTargetBright;

  decimal_t finalTargetDark;
  decimal_t finalTargetBright;

  decimal_t limitCurrentMin;
  decimal_t limitCurrentMax;

  decimal_t limitOffsetMin;
  decimal_t limitOffsetMax;
} AutoCalParam_t;   // 13x4 = 52 bytes


template <typename T, size_t N>
struct PacketT
{
  T data[N];  // packed sample pair
};

typedef PacketT<sample2_t, SAMPLES_PER_PACKET> FrondPacket, *FrondPacketPtr;

#pragma pack()
