#ifndef WS2812_H
#define WS2812_H

#include "main.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WS2812_LED_COUNT 47U

/* Call from the main context after MX_DMA_Init() and MX_TIM1_Init().
 * Blocks for about 2.1 ms with interrupts enabled; RGB range is 0..255.
 * The strip retains its color until another frame or power loss.
 */
HAL_StatusTypeDef WS2812_ShowColor(uint8_t red, uint8_t green, uint8_t blue);

#ifdef __cplusplus
}
#endif
#endif
