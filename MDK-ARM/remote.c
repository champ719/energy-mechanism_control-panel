#include "remote.h"
#include "main.h"
#include "can_receive.h"

extern UART_HandleTypeDef huart3;
extern uint8_t receive_data[REMOTE_SBUS_FRAME_LENGTH];
uint16_t channel[REMOTE_SBUS_CHANNEL_COUNT];
uint16_t switch_remote[REMOTE_SWITCH_COUNT];

static uint16_t sbus_to_remote_switch(uint16_t channel_value)
{   
    if (channel_value < 600U) // 实测三段分别为353,1024,1694
    {
        return REMOTE_SWITCH_UP;
    }

    if (channel_value > 1400U)
    {
        return REMOTE_SWITCH_DOWN;
    }

    

    return REMOTE_SWITCH_MID;
}

static uint8_t sbus_frame_is_valid(const uint8_t *frame)
{
    if (frame[0] != 0x0FU)
    {
        return 0U;
    }

    if ((frame[24] != 0x00U) && (frame[24] != 0x04U) && (frame[24] != 0x14U) && (frame[24] != 0x24U) && (frame[24] != 0x34U))
    {
        return 0U;
    }

    return 1U;
}

void read_remote(uint8_t *receive_data, uint16_t *channel, uint16_t *switch_remote)
{
    if (sbus_frame_is_valid(receive_data) == 0U)
    {
        return;
    }

    channel[0] = (uint16_t)((receive_data[1] | (receive_data[2] << 8U)) & 0x07FFU);
    channel[1] = (uint16_t)(((receive_data[2] >> 3U) | (receive_data[3] << 5U)) & 0x07FFU);
    channel[2] = (uint16_t)(((receive_data[3] >> 6U) | (receive_data[4] << 2U) | (receive_data[5] << 10U)) & 0x07FFU);
    channel[3] = (uint16_t)(((receive_data[5] >> 1U) | (receive_data[6] << 7U)) & 0x07FFU);
    channel[4] = (uint16_t)(((receive_data[6] >> 4U) | (receive_data[7] << 4U)) & 0x07FFU);
    channel[5] = (uint16_t)(((receive_data[7] >> 7U) | (receive_data[8] << 1U) | (receive_data[9] << 9U)) & 0x07FFU);
    channel[6] = (uint16_t)(((receive_data[9] >> 2U) | (receive_data[10] << 6U)) & 0x07FFU);
    channel[7] = (uint16_t)(((receive_data[10] >> 5U) | (receive_data[11] << 3U)) & 0x07FFU);

    switch_remote[REMOTE_SWITCH_SA] = sbus_to_remote_switch(channel[4]);
    switch_remote[REMOTE_SWITCH_SB] = sbus_to_remote_switch(channel[5]);
    switch_remote[REMOTE_SWITCH_SC] = sbus_to_remote_switch(channel[6]);     
    switch_remote[REMOTE_SWITCH_SD] = sbus_to_remote_switch(channel[7]);     
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart3)
    {
        read_remote(receive_data, channel, switch_remote);
        HAL_UART_Receive_DMA(&huart3, receive_data, REMOTE_SBUS_FRAME_LENGTH);
    }
}
