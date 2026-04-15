#ifndef _REMOTE_H
#define _REMOTE_H

#include "struct_typedef.h"

#define REMOTE_SBUS_FRAME_LENGTH 25U
#define REMOTE_SBUS_CHANNEL_COUNT 8U

typedef enum
{
    REMOTE_SWITCH_UP = 1U,
    REMOTE_SWITCH_DOWN = 2U,
    REMOTE_SWITCH_MID = 3U,
} remote_switch_state_e;

typedef enum
{
    REMOTE_SWITCH_SA = 0U,
    REMOTE_SWITCH_SB,
    REMOTE_SWITCH_SC,
    REMOTE_SWITCH_SD,
    REMOTE_SWITCH_COUNT
} remote_switch_index_e;

extern uint16_t channel[REMOTE_SBUS_CHANNEL_COUNT];
extern uint16_t switch_remote[REMOTE_SWITCH_COUNT];

void read_remote(uint8_t *receive_data, uint16_t *channel, uint16_t *switch_remote);

#endif
