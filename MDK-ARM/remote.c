#include "remote.h"
#include "usart.h"
#include <string.h>

#define REMOTE_DMA_BUFFER_LENGTH (2U * REMOTE_SBUS_FRAME_LENGTH)
#define SBUS_FLAG_FRAME_LOST 0x04U
#define SBUS_FLAG_FAILSAFE 0x08U

uint16_t channel[REMOTE_SBUS_CHANNEL_COUNT];
uint16_t switch_remote[REMOTE_SWITCH_COUNT];
volatile remote_diagnostics_t remote_diagnostics;

/* Circular DMA keeps receiving while either completed half is parsed. */
static uint8_t remote_rx_dma_buffer[REMOTE_DMA_BUFFER_LENGTH];
static uint8_t stream_frame[REMOTE_SBUS_FRAME_LENGTH];
static uint8_t stream_used;
static volatile uint8_t pending_frame[REMOTE_SBUS_FRAME_LENGTH];
static volatile uint8_t pending_ready;
static volatile uint32_t pending_ms;
static volatile uint32_t last_rx_ms;
static volatile uint8_t recovery_requested;

static uint16_t sbus_to_remote_switch(uint16_t channel_value)
{
    /* Measured switch positions: 353, 1024, 1694. */
    if (channel_value < 600U)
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
    if ((frame[0] != 0x0FU) || ((frame[23] & 0xF0U) != 0U))
    {
        return 0U;
    }
    if ((frame[24] != 0x00U) && (frame[24] != 0x04U) &&
        (frame[24] != 0x14U) && (frame[24] != 0x24U) && (frame[24] != 0x34U))
    {
        return 0U;
    }
    return 1U;
}

void read_remote(const uint8_t *receive_data, uint16_t *channel, uint16_t *switch_remote)
{
    if ((sbus_frame_is_valid(receive_data) == 0U) ||
        ((receive_data[23] & (SBUS_FLAG_FRAME_LOST | SBUS_FLAG_FAILSAFE)) != 0U))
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

static void remote_set_offline(void)
{
    uint8_t i;
    remote_diagnostics.online = 0U;
    for (i = 0U; i < REMOTE_SBUS_CHANNEL_COUNT; i++)
    {
        channel[i] = 1024U;
    }
    switch_remote[REMOTE_SWITCH_SD] = REMOTE_SWITCH_DOWN;
}

static void remote_receive_bytes(const uint8_t *data, uint16_t length)
{
    uint16_t i;
    uint8_t j;

    if (recovery_requested != 0U)
    {
        return;
    }
    last_rx_ms = HAL_GetTick();
    remote_diagnostics.rx_bytes += length;

    for (i = 0U; i < length; i++)
    {
        stream_frame[stream_used++] = data[i];
        if (stream_used < REMOTE_SBUS_FRAME_LENGTH)
        {
            continue;
        }
        if (sbus_frame_is_valid(stream_frame) == 0U)
        {
            /* Slide one byte, including across DMA halves, until aligned. */
            memmove(stream_frame, stream_frame + 1U, REMOTE_SBUS_FRAME_LENGTH - 1U);
            stream_used--;
            remote_diagnostics.discarded_bytes++;
            continue;
        }

        if ((stream_frame[23] & SBUS_FLAG_FRAME_LOST) != 0U)
        {
            remote_diagnostics.lost_frames++;
        }
        if ((stream_frame[23] & SBUS_FLAG_FAILSAFE) != 0U)
        {
            remote_diagnostics.failsafe_frames++;
        }
        if ((stream_frame[23] & (SBUS_FLAG_FRAME_LOST | SBUS_FLAG_FAILSAFE)) == 0U)
        {
            remote_diagnostics.valid_frames++;
        }
        for (j = 0U; j < REMOTE_SBUS_FRAME_LENGTH; j++)
        {
            pending_frame[j] = stream_frame[j];
        }
        pending_ms = last_rx_ms;
        pending_ready = 1U;
        stream_used = 0U;
    }
}

static void remote_restart(void)
{
    HAL_StatusTypeDef status;

    remote_set_offline();
    /* Keep SysTick enabled: HAL DMA abort has a tick based timeout. */
    HAL_NVIC_DisableIRQ(USART3_IRQn);
    HAL_NVIC_DisableIRQ(DMA1_Stream1_IRQn);
    status = HAL_UART_AbortReceive(&huart3);
    if ((status == HAL_OK) &&
        ((huart3.hdmarx->State == HAL_DMA_STATE_BUSY) ||
         ((huart3.hdmarx->Instance->CR & DMA_SxCR_EN) != 0U)))
    {
        status = HAL_DMA_Abort(huart3.hdmarx);
    }
    stream_used = 0U;
    pending_ready = 0U;
    recovery_requested = 0U;
    HAL_NVIC_ClearPendingIRQ(USART3_IRQn);
    HAL_NVIC_ClearPendingIRQ(DMA1_Stream1_IRQn);
    remote_diagnostics.restart_count++;
    if (status == HAL_OK)
    {
        status = HAL_UART_Receive_DMA(&huart3, remote_rx_dma_buffer, REMOTE_DMA_BUFFER_LENGTH);
        /* This HAL version does not propagate HAL_DMA_Start_IT failures. */
        if ((status == HAL_OK) && ((huart3.hdmarx->Instance->CR & DMA_SxCR_EN) == 0U))
        {
            status = HAL_ERROR;
        }
    }
    if (status != HAL_OK)
    {
        remote_diagnostics.restart_failures++;
        recovery_requested = 1U;
    }
    last_rx_ms = HAL_GetTick();
    HAL_NVIC_EnableIRQ(DMA1_Stream1_IRQn);
    HAL_NVIC_EnableIRQ(USART3_IRQn);
}

void remote_init(void)
{
    uint8_t i;
    for (i = 0U; i < REMOTE_SWITCH_COUNT; i++)
    {
        switch_remote[i] = REMOTE_SWITCH_MID;
    }
    remote_restart();
}

void remote_poll(void)
{
    uint8_t frame[REMOTE_SBUS_FRAME_LENGTH];
    uint8_t ready;
    uint8_t i;
    uint32_t frame_ms;
    uint32_t primask;
    uint32_t rx_ms = last_rx_ms;
    uint32_t now_ms = HAL_GetTick();

    if ((recovery_requested != 0U) || (huart3.RxState != HAL_UART_STATE_BUSY_RX) ||
        ((huart3.Instance->CR3 & USART_CR3_DMAR) == 0U) ||
        ((huart3.hdmarx->Instance->CR & DMA_SxCR_EN) == 0U) ||
        ((uint32_t)(now_ms - rx_ms) >= REMOTE_RX_TIMEOUT_MS))
    {
        remote_restart();
        return;
    }

    /* Publish complete frames to the main loop; channel arrays have one writer. */
    primask = __get_PRIMASK();
    __disable_irq();
    ready = pending_ready;
    frame_ms = pending_ms;
    for (i = 0U; i < REMOTE_SBUS_FRAME_LENGTH; i++)
    {
        frame[i] = pending_frame[i];
    }
    pending_ready = 0U;
    if (recovery_requested != 0U)
    {
        ready = 0U;
    }
    __set_PRIMASK(primask);
    now_ms = HAL_GetTick();

    if (ready != 0U)
    {
        if ((frame[23] & SBUS_FLAG_FAILSAFE) != 0U)
        {
            remote_set_offline();
        }
        else if (((frame[23] & SBUS_FLAG_FRAME_LOST) == 0U) &&
                 ((uint32_t)(now_ms - frame_ms) < REMOTE_RX_TIMEOUT_MS))
        {
            read_remote(frame, channel, switch_remote);
            remote_diagnostics.last_valid_ms = frame_ms;
            remote_diagnostics.online = 1U;
        }
    }
    if ((recovery_requested != 0U) ||
        ((uint32_t)(now_ms - remote_diagnostics.last_valid_ms) >= REMOTE_RX_TIMEOUT_MS))
    {
        remote_set_offline();
    }
}

void HAL_UART_RxHalfCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart3)
    {
        remote_receive_bytes(remote_rx_dma_buffer, REMOTE_SBUS_FRAME_LENGTH);
    }
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart3)
    {
        remote_receive_bytes(remote_rx_dma_buffer + REMOTE_SBUS_FRAME_LENGTH,
                             REMOTE_SBUS_FRAME_LENGTH);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart3)
    {
        remote_diagnostics.uart_errors++;
        remote_diagnostics.last_uart_error = huart->ErrorCode;
        recovery_requested = 1U;
        pending_ready = 0U;
    }
}
