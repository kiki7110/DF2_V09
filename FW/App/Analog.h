#pragma once

#include <stdbool.h>
#include <string.h>
#include <cmsis_os2.h>
#include "AD5241.h"
#include "AD5175.h"
#include "AD5272.h"

#define NUM_OF_PACKETS      4
#define SAMPLES_PER_PACKET  511

// Thread flags for main thread - Button, USB RX message (every line)
#define THREAD_FLAG_RXMSG     1
#define THREAD_FLAG_BUTTON    2
#define THREAD_FLAG_QUIT      8

typedef struct 
{
	AD5272 current;
	AD5241 offset;
	AD5175 gain;
} ChannelControl_t;

