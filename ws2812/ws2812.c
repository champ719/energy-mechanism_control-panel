#include "ws2812.h"
#include "tim.h"

/* TIM1: 168 MHz, PSC=0, ARR=209, 1.25 us per bit.
 * Zero: 0.375 us high; one: 0.75 us high.
 * 256 zero-duty periods provide 320 us reset at BOTH ends of a frame.
 */
#define WS2812_ZERO_TICKS    63U
#define WS2812_ONE_TICKS     126U
#define WS2812_RESET_SLOTS   256U
#define WS2812_FRAME_SLOTS   (2U * WS2812_RESET_SLOTS + WS2812_LED_COUNT * 24U)
#define WS2812_TIMEOUT_MS    20U

/* Static SRAM buffer: do not place in CCM, which DMA cannot access. */
static uint16_t pwm_frame[WS2812_FRAME_SLOTS];
static volatile uint8_t transfer_busy;
static volatile HAL_StatusTypeDef transfer_result;

static void encode_byte(uint16_t *destination, uint8_t value)
{
  uint8_t bit;
  for (bit = 0U; bit < 8U; ++bit)
  {
    destination[bit] = (value & (0x80U >> bit)) ?
                       WS2812_ONE_TICKS : WS2812_ZERO_TICKS;
  }
}

HAL_StatusTypeDef WS2812_ShowColor(uint8_t red, uint8_t green, uint8_t blue)
{
  uint32_t start;
  uint16_t led;
  HAL_StatusTypeDef status;

  if (transfer_busy != 0U)
  {
    return HAL_BUSY;
  }
  if (htim1.Instance != TIM1 || htim1.State != HAL_TIM_STATE_READY ||
      htim1.hdma[TIM_DMA_ID_CC1] == NULL)
  {
    return HAL_ERROR;
  }

  /* Reset slots remain zero in the statically initialized buffer. */
  for (led = 0U; led < WS2812_LED_COUNT; ++led)
  {
    uint16_t *pixel = &pwm_frame[WS2812_RESET_SLOTS + led * 24U];
    encode_byte(pixel, green);
    encode_byte(pixel + 8U, red);
    encode_byte(pixel + 16U, blue);
  }

  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0U);
  /* Load the zero compare preload before starting the first period. */
  htim1.Instance->EGR = TIM_EGR_UG;
  __HAL_TIM_CLEAR_FLAG(&htim1, TIM_FLAG_UPDATE | TIM_FLAG_CC1);
  __HAL_TIM_SET_COUNTER(&htim1, 0U);
  transfer_result = HAL_OK;
  transfer_busy = 1U;
  status = HAL_TIM_PWM_Start_DMA(&htim1, TIM_CHANNEL_1,
                                (uint32_t *)pwm_frame, WS2812_FRAME_SLOTS);
  if (status != HAL_OK)
  {
    HAL_TIM_PWM_Stop_DMA(&htim1, TIM_CHANNEL_1);
    transfer_busy = 0U;
    return status;
  }
  __HAL_DMA_DISABLE_IT(&hdma_tim1_ch1, DMA_IT_HT);

  start = HAL_GetTick();
  while (transfer_busy != 0U)
  {
    if ((HAL_GetTick() - start) >= WS2812_TIMEOUT_MS)
    {
      HAL_TIM_PWM_Stop_DMA(&htim1, TIM_CHANNEL_1);
      __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0U);
      transfer_busy = 0U;
      return HAL_TIMEOUT;
    }
  }
  return transfer_result;
}

void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *htim)
{
  if (htim == &htim1 && htim->Channel == HAL_TIM_ACTIVE_CHANNEL_1)
  {
    /* The trailing reset has already elapsed; the last compare is zero. */
    HAL_TIM_PWM_Stop_DMA(htim, TIM_CHANNEL_1);
    transfer_busy = 0U;
  }
}

void HAL_TIM_ErrorCallback(TIM_HandleTypeDef *htim)
{
  if (htim == &htim1)
  {
    HAL_TIM_PWM_Stop_DMA(htim, TIM_CHANNEL_1);
    __HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_1, 0U);
    transfer_result = HAL_ERROR;
    transfer_busy = 0U;
  }
}
