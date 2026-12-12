#ifndef REMOTE_TEST_USART_H
#define REMOTE_TEST_USART_H

#include "struct_typedef.h"

typedef enum { HAL_OK, HAL_ERROR, HAL_BUSY, HAL_TIMEOUT } HAL_StatusTypeDef;
typedef struct { uint32_t CR; } DMA_Stream_TypeDef;
typedef struct { uint32_t CR3; } USART_TypeDef;
typedef struct
{
    DMA_Stream_TypeDef *Instance;
    uint32_t State;
} DMA_HandleTypeDef;
typedef struct
{
    USART_TypeDef *Instance;
    DMA_HandleTypeDef *hdmarx;
    uint32_t RxState;
    uint32_t ErrorCode;
} UART_HandleTypeDef;

#define DMA_SxCR_EN 1U
#define USART_CR3_DMAR 64U
#define HAL_DMA_STATE_READY 0U
#define HAL_DMA_STATE_BUSY 1U
#define HAL_UART_STATE_READY 0U
#define HAL_UART_STATE_BUSY_RX 1U
#define USART3_IRQn 39
#define DMA1_Stream1_IRQn 12

extern UART_HandleTypeDef huart3;
uint32_t HAL_GetTick(void);
uint32_t __get_PRIMASK(void);
void __disable_irq(void);
void __set_PRIMASK(uint32_t value);
void HAL_NVIC_DisableIRQ(int irq);
void HAL_NVIC_EnableIRQ(int irq);
void HAL_NVIC_ClearPendingIRQ(int irq);
HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *huart);
HAL_StatusTypeDef HAL_DMA_Abort(DMA_HandleTypeDef *hdma);
HAL_StatusTypeDef HAL_UART_Receive_DMA(UART_HandleTypeDef *huart, uint8_t *data, uint16_t size);

#endif
