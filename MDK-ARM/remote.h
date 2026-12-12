#ifndef _REMOTE_H
#define _REMOTE_H

#include "struct_typedef.h"

#define REMOTE_SBUS_FRAME_LENGTH 25U
#define REMOTE_SBUS_CHANNEL_COUNT 8U
#define REMOTE_RX_TIMEOUT_MS 100U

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

typedef struct
{
    uint32_t rx_bytes;
    uint32_t valid_frames;
    uint32_t discarded_bytes;
    uint32_t lost_frames;
    uint32_t failsafe_frames;
    uint32_t uart_errors;
    uint32_t last_uart_error;
    uint32_t restart_count;
    uint32_t restart_failures;
    uint32_t last_valid_ms;
    uint8_t online;
} remote_diagnostics_t;

extern volatile remote_diagnostics_t remote_diagnostics;

/* Call init once after USART3 initialization, and poll in every main loop. */
void remote_init(void);
void remote_poll(void);
void read_remote(const uint8_t *receive_data, uint16_t *channel, uint16_t *switch_remote);

#endif
