/* Host regression tests compile the production receiver with a small HAL stub.
 * gcc -std=c99 -Wall -Wextra -Werror -Itests/remote -Iapplication 
 *     tests/remote/remote_test.c -o tests/remote/remote_test.exe
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../MDK-ARM/remote.c"

static DMA_Stream_TypeDef dma_registers;
static USART_TypeDef uart_registers;
static DMA_HandleTypeDef dma = { &dma_registers, HAL_DMA_STATE_READY };
UART_HandleTypeDef huart3 = { &uart_registers, &dma, HAL_UART_STATE_READY, 0U };
static uint32_t tick_ms;
static uint32_t irq_mask;
static uint8_t *dma_destination;
static uint16_t dma_length;
static uint16_t dma_position;
static uint8_t fail_dma_start;
static uint8_t fail_abort;
static uint8_t publish_during_tick;
static uint8_t tick_frame[REMOTE_SBUS_FRAME_LENGTH];
static unsigned checks;

#define CHECK(condition) do { checks++; if (!(condition)) { \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); exit(1); \
} } while (0)

uint32_t HAL_GetTick(void)
{
    /* Model an RX interrupt occurring exactly at a SysTick boundary. */
    if (publish_during_tick != 0U)
    {
        publish_during_tick = 0U;
        tick_ms++;
        remote_receive_bytes(tick_frame, sizeof(tick_frame));
    }
    return tick_ms;
}
uint32_t __get_PRIMASK(void) { return irq_mask; }
void __disable_irq(void) { irq_mask = 1U; }
void __set_PRIMASK(uint32_t value) { irq_mask = value; }
void HAL_NVIC_DisableIRQ(int irq) { (void)irq; }
void HAL_NVIC_EnableIRQ(int irq) { (void)irq; }
void HAL_NVIC_ClearPendingIRQ(int irq) { (void)irq; }
HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *huart)
{
    if (fail_abort != 0U) { return HAL_TIMEOUT; }
    huart->RxState = HAL_UART_STATE_READY;
    huart->Instance->CR3 &= ~USART_CR3_DMAR;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_DMA_Abort(DMA_HandleTypeDef *hdma)
{
    hdma->Instance->CR &= ~DMA_SxCR_EN;
    hdma->State = HAL_DMA_STATE_READY;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_UART_Receive_DMA(UART_HandleTypeDef *huart, uint8_t *data, uint16_t size)
{
    if (huart->RxState != HAL_UART_STATE_READY) { return HAL_BUSY; }
    dma_destination = data;
    dma_length = size;
    dma_position = 0U;
    huart->RxState = HAL_UART_STATE_BUSY_RX;
    huart->ErrorCode = 0U;
    huart->Instance->CR3 |= USART_CR3_DMAR;
    if (fail_dma_start == 0U)
    {
        huart->hdmarx->Instance->CR |= DMA_SxCR_EN;
        huart->hdmarx->State = HAL_DMA_STATE_BUSY;
    }
    return HAL_OK;
}

static void make_frame(uint8_t *frame, const uint16_t *values, uint8_t flags)
{
    unsigned ch, bit;
    memset(frame, 0, REMOTE_SBUS_FRAME_LENGTH);
    frame[0] = 0x0FU;
    for (ch = 0U; ch < REMOTE_SBUS_CHANNEL_COUNT; ch++)
    {
        for (bit = 0U; bit < 11U; bit++)
        {
            unsigned packed_bit = ch * 11U + bit;
            if ((values[ch] & (1U << bit)) != 0U)
            {
                frame[1U + packed_bit / 8U] |= (uint8_t)(1U << (packed_bit % 8U));
            }
        }
    }
    frame[23] = flags;
}

static void feed(const uint8_t *data, unsigned length)
{
    unsigned i;
    CHECK((dma.Instance->CR & DMA_SxCR_EN) != 0U);
    CHECK(dma_length == 2U * REMOTE_SBUS_FRAME_LENGTH);
    for (i = 0U; i < length; i++)
    {
        dma_destination[dma_position++] = data[i];
        if (dma_position == dma_length / 2U)
        {
            HAL_UART_RxHalfCpltCallback(&huart3);
        }
        else if (dma_position == dma_length)
        {
            dma_position = 0U;
            HAL_UART_RxCpltCallback(&huart3);
        }
    }
}

static void send_frame(const uint8_t *frame)
{
    tick_ms += 7U;
    feed(frame, REMOTE_SBUS_FRAME_LENGTH);
}

int main(void)
{
    const uint16_t values[8] = {172U, 1024U, 1811U, 2047U, 353U, 1024U, 1694U, 353U};
    uint8_t frame[25], bad[25], noise[25];
    uint32_t previous, restarts;
    unsigned offset, i;

    make_frame(frame, values, 0U);
    remote_init();
    CHECK(remote_diagnostics.online == 0U);
    CHECK(switch_remote[REMOTE_SWITCH_SD] == REMOTE_SWITCH_DOWN);
    send_frame(frame);
    remote_poll();
    CHECK(remote_diagnostics.online == 1U);
    CHECK(memcmp(channel, values, sizeof(values)) == 0);
    CHECK(switch_remote[REMOTE_SWITCH_SA] == REMOTE_SWITCH_UP);
    CHECK(switch_remote[REMOTE_SWITCH_SB] == REMOTE_SWITCH_MID);
    CHECK(switch_remote[REMOTE_SWITCH_SC] == REMOTE_SWITCH_DOWN);
    CHECK(switch_remote[REMOTE_SWITCH_SD] == REMOTE_SWITCH_UP);
    restarts = remote_diagnostics.restart_count;
    for (i = 0U; i < 5000U; i++) { send_frame(frame); remote_poll(); }
    CHECK(remote_diagnostics.restart_count == restarts);
    CHECK(remote_diagnostics.online == 1U);

    /* Every possible initial byte offset, across alternating DMA halves. */
    memset(noise, 0xAA, sizeof(noise));
    for (offset = 1U; offset < 25U; offset++)
    {
        remote_init();
        feed(noise, offset);
        for (i = 0U; i < 3U; i++) { send_frame(frame); }
        remote_poll();
        CHECK(remote_diagnostics.online == 1U);
        CHECK(memcmp(channel, values, sizeof(values)) == 0);
    }

    /* A missing byte and then an inserted byte cannot leave permanent skew. */
    remote_init();
    previous = remote_diagnostics.discarded_bytes;
    feed(frame, 10U);
    feed(frame + 11U, 14U);
    for (i = 0U; i < 3U; i++) { send_frame(frame); }
    feed(noise, 1U);
    for (i = 0U; i < 3U; i++) { send_frame(frame); }
    remote_poll();
    CHECK(remote_diagnostics.discarded_bytes > previous);
    CHECK(remote_diagnostics.online == 1U);
    CHECK(memcmp(channel, values, sizeof(values)) == 0);

    /* Malformed footers/flags are rejected; normal data restores alignment. */
    memcpy(bad, frame, sizeof(bad));
    bad[24] = 0xFFU;
    feed(bad, sizeof(bad));
    for (i = 0U; i < 3U; i++) { send_frame(frame); }
    remote_poll();
    CHECK(remote_diagnostics.online == 1U);
    CHECK(memcmp(channel, values, sizeof(values)) == 0);

    /* Any HAL UART error requests recovery, including PE/NE/FE/ORE/DMA. */
    for (i = 1U; i <= 16U; i <<= 1U)
    {
        huart3.ErrorCode = i;
        HAL_UART_ErrorCallback(&huart3);
        previous = remote_diagnostics.restart_count;
        remote_poll();
        CHECK(remote_diagnostics.last_uart_error == i);
        CHECK(remote_diagnostics.restart_count == previous + 1U);
        CHECK(remote_diagnostics.online == 0U);
        send_frame(frame);
        remote_poll();
        CHECK(remote_diagnostics.online == 1U);
    }

    /* Disconnection, silent DMA stop, and missing DMAR all recover. */
    tick_ms += REMOTE_RX_TIMEOUT_MS;
    remote_poll();
    CHECK(remote_diagnostics.online == 0U);
    CHECK(switch_remote[REMOTE_SWITCH_SD] == REMOTE_SWITCH_DOWN);
    send_frame(frame); remote_poll();
    CHECK(remote_diagnostics.online == 1U);
    dma.Instance->CR &= ~DMA_SxCR_EN;
    remote_poll();
    CHECK(remote_diagnostics.online == 0U);
    send_frame(frame); remote_poll();
    huart3.Instance->CR3 &= ~USART_CR3_DMAR;
    remote_poll();
    send_frame(frame); remote_poll();
    CHECK(remote_diagnostics.online == 1U);

    /* Lost/failsafe frames must not keep stale run commands alive. */
    make_frame(bad, values, SBUS_FLAG_FRAME_LOST);
    previous = remote_diagnostics.last_valid_ms;
    tick_ms += REMOTE_RX_TIMEOUT_MS;
    send_frame(bad); remote_poll();
    CHECK(remote_diagnostics.last_valid_ms == previous);
    CHECK(remote_diagnostics.online == 0U);
    send_frame(frame); remote_poll();
    CHECK(remote_diagnostics.online == 1U);
    make_frame(bad, values, SBUS_FLAG_FAILSAFE);
    send_frame(bad); remote_poll();
    CHECK(remote_diagnostics.online == 0U);
    CHECK(channel[1] == 1024U);
    send_frame(frame); remote_poll();
    CHECK(remote_diagnostics.online == 1U);

    /* HAL hides DMA start failure: verify register checks and a later retry. */
    dma.Instance->CR &= ~DMA_SxCR_EN;
    fail_dma_start = 1U;
    previous = remote_diagnostics.restart_failures;
    remote_poll();
    CHECK(remote_diagnostics.restart_failures == previous + 1U);
    CHECK(remote_diagnostics.online == 0U);
    fail_dma_start = 0U;
    remote_poll(); send_frame(frame); remote_poll();
    CHECK(remote_diagnostics.online == 1U);
    fail_abort = 1U;
    recovery_requested = 1U;
    remote_poll();
    CHECK(remote_diagnostics.online == 0U);
    fail_abort = 0U;
    remote_poll(); send_frame(frame); remote_poll();
    CHECK(remote_diagnostics.online == 1U);

    /* Tick rollover and an interrupt during tick sampling must stay online. */
    tick_ms = 0xFFFFFFF0U;
    remote_init(); send_frame(frame); remote_poll();
    send_frame(frame); remote_poll();
    send_frame(frame); remote_poll();
    CHECK(remote_diagnostics.online == 1U);
    memcpy(tick_frame, frame, sizeof(frame));
    restarts = remote_diagnostics.restart_count;
    publish_during_tick = 1U;
    remote_poll();
    CHECK(remote_diagnostics.online == 1U);
    CHECK(remote_diagnostics.restart_count == restarts);
    CHECK(irq_mask == 0U);

    printf("PASS: %u checks; 5000 continuous frames, all offsets, dropped/inserted bytes, "
           "UART errors, DMA recovery, timeouts, failsafe, tick rollover.\n", checks);
    return 0;
}
