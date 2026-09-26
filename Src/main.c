/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * <h2><center>&copy; Copyright (c) 2019 STMicroelectronics.
  * All rights reserved.</center></h2>
  *
  * This software component is licensed by ST under BSD 3-Clause license,
  * the "License"; You may not use this file except in compliance with the
  * License. You may obtain a copy of the License at:
  *                        opensource.org/licenses/BSD-3-Clause
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "can.h"
#include "dma.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "CAN_receive.h"
#include "energy_mechanism/energy_mechanism.h"
#include "pid.h"
#include "remote.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
motor_measure_t motor_chassis;
PID_t PID_moter1;

uint8_t receive_data[REMOTE_SBUS_FRAME_LENGTH];
uint8_t Sine_state;
uint8_t hitted[SMALL_ENERGY_ARMOR_COUNT];
uint8_t color = 0U;
uint8_t rotation_direction = 0U;
uint8_t energy_mode = ENERGY_MODE_BIG;
uint8_t last_channel_state = 1U; // 0: up, 1: mid, 2: down

/* 调试变量：单位均为3508电机转子转速 rpm。 */
volatile int16_t big_energy_target_speed_rpm = 0;
volatile int16_t big_energy_current_speed_rpm = 0;
volatile int16_t small_energy_target_speed_rpm = 0;
volatile int16_t small_energy_current_speed_rpm = 0;

/* 电机速度一阶低通滤波：alpha越小越平滑，但延迟越大。 */
volatile float motor_speed_filtered_rpm = 0.0f;
volatile float motor_speed_filter_alpha = 0.05f;

float pid_kp = 85.0f;
float pid_ki = 0.0f;
float pid_kd = 2.0f;
float pid_i_limit = 5000.0f;
int16_t pid_out_limit = 16000;

energy_mechanism_t g_energy_mechanism;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void sanitize_remote_channels(void);
static uint8_t remote_is_run_enabled(void);
static uint8_t remote_get_energy_mode(void);
static uint8_t remote_get_rotation_direction(void);
static uint8_t remote_get_color(void);
static void stop_all_motors(void);
static void send_light_frames(uint8_t hit_state);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void sanitize_remote_channels(void)
{
    uint8_t i = 0U;

    for (i = 0U; i < REMOTE_SBUS_CHANNEL_COUNT; i++)
    {
        if (channel[i] < 172U || channel[i] > 1811U)
        {
            channel[i] = 1024U;
        }
    }
}

static uint8_t remote_is_run_enabled(void)
{
    /* SD上=运行，SD下=急停 */
    if (switch_remote[REMOTE_SWITCH_SD] != REMOTE_SWITCH_DOWN)
    {
        return 1U;
    }

    return 0U;
}

static uint8_t remote_get_energy_mode(void)
{
    /* SC上=大能量机关，中/下=小能量机关 */
    if (switch_remote[REMOTE_SWITCH_SC] == REMOTE_SWITCH_UP)
    {
        return ENERGY_MODE_BIG;
    }

    return ENERGY_MODE_SMALL;
}

static uint8_t remote_get_rotation_direction(void)
{
    /* SB上=顺时针，下=逆时针，中间默认逆时针 */
    if (switch_remote[REMOTE_SWITCH_SB] == REMOTE_SWITCH_UP)
    {
        return 1U;
    }

    return 0U;
}

static uint8_t remote_get_color(void)
{
    /* SA上=一种颜色，下=另一种颜色 */
    if (switch_remote[REMOTE_SWITCH_SA] == REMOTE_SWITCH_UP)
    {
        return 1U;
    }

    return 0U;
}

static void stop_all_motors(void)
{
    big_energy_target_speed_rpm = 0;
    small_energy_target_speed_rpm = 0;
    PID_moter1.I = 0.0f;
    PID_moter1.pre_error = 0.0f;
    PID_moter1.error = 0.0f;
    PID_moter1.output = 0;
    ctrl_3508(0);
}

static void send_light_frames(uint8_t hit_state)
{
    static const uint16_t ws2812_ids[SMALL_ENERGY_ARMOR_COUNT] = 
    {0x001U, 0x002U, 0x003U, 0x004U, 0x005U};

    const uint8_t *light_state = energy_mechanism_get_light_state(&g_energy_mechanism);

    for (uint8_t i = 0U; i < SMALL_ENERGY_ARMOR_COUNT; i++)
    {
        Ctrl_ws2812(ws2812_ids[i], light_state[i], hit_state, color);
        HAL_Delay(1);
    }
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_CAN1_Init();
  MX_CAN2_Init();
  MX_USART3_UART_Init();
  /* USER CODE BEGIN 2 */
  can_filter_init();
  HAL_UART_Receive_DMA(&huart3, receive_data, REMOTE_SBUS_FRAME_LENGTH);

  PID_moter1.Kp = pid_kp;
  PID_moter1.Ki = pid_ki;
  PID_moter1.Kd = pid_kd;
  PID_moter1.I_limit = pid_i_limit;
  PID_moter1.out_limit = pid_out_limit;

  energy_mechanism_init(&g_energy_mechanism, HAL_GetTick());
  
  /* 初始化后立即发送一次OFF命令关闭所有灯，确保灯板状态同步 */
  {
      uint8_t i = 0U;
      static const uint16_t ws2812_ids[SMALL_ENERGY_ARMOR_COUNT] = {0x001U, 0x002U, 0x003U, 0x004U, 0x005U};
      for (i = 0U; i < SMALL_ENERGY_ARMOR_COUNT; i++)
      {
          Ctrl_ws2812(ws2812_ids[i], 0U, 0U, 0U);  /* light_state=0(OFF), hit_state=0, color=0 */
          HAL_Delay(1);
      }
  }
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {		
			
//		 测试装甲灯效	
		                         
//		Ctrl_ws2812(0x001U, 1U, 1U, 0U);
//			HAL_Delay(100);
//		Ctrl_ws2812(0x002U, 1U, 2U, 0U); 
//			HAL_Delay(100);
//		Ctrl_ws2812(0x003U, 1U, 3U, 0U);  
//			HAL_Delay(100);
//		Ctrl_ws2812(0x004U, 1U, 4U, 0U); 
//			HAL_Delay(100);
//		Ctrl_ws2812(0x005U, 1U, 5U, 0U); 
//			HAL_Delay(100);
		

		
//		这是有遥控器的正常版本
		
    uint32_t now_ms = HAL_GetTick();
    sanitize_remote_channels();

    Sine_state = remote_is_run_enabled();
    energy_mode = remote_get_energy_mode();
    rotation_direction = remote_get_rotation_direction();
    color = remote_get_color();
    energy_mechanism_set_mode(&g_energy_mechanism, energy_mode, now_ms);

    {
        float alpha = motor_speed_filter_alpha;
        if (alpha < 0.0f)
        {
            alpha = 0.0f;
        }
        else if (alpha > 1.0f)
        {
            alpha = 1.0f;
        }

        motor_speed_filtered_rpm += alpha * ((float)motor_chassis.speed_rpm -
                                             motor_speed_filtered_rpm);
    }

    /* 调试变量记录滤波后的反馈；原始反馈仍为motor_chassis.speed_rpm。 */
    if (energy_mode == ENERGY_MODE_BIG)
    {
        big_energy_current_speed_rpm = (int16_t)motor_speed_filtered_rpm;
        small_energy_current_speed_rpm = 0;
    }
    else
    {
        big_energy_current_speed_rpm = 0;
        small_energy_current_speed_rpm = (int16_t)motor_speed_filtered_rpm;
    }

    PID_moter1.Kp = pid_kp;   
    PID_moter1.Ki = pid_ki;
    PID_moter1.Kd = pid_kd;
    PID_moter1.I_limit = pid_i_limit;
    PID_moter1.out_limit = pid_out_limit;

    if (Sine_state != 0U)
    {
        energy_mechanism_update(&g_energy_mechanism, now_ms);
        energy_mechanism_apply_hits(&g_energy_mechanism, hitted, now_ms);

        // Stop motor if energy mechanism success
        if ((energy_mode == ENERGY_MODE_BIG && energy_mechanism_get_state(&g_energy_mechanism) == BIG_ENERGY_STATE_SUCCESS) ||
            (energy_mode == ENERGY_MODE_SMALL && energy_mechanism_get_state(&g_energy_mechanism) == SMALL_ENERGY_STATE_SUCCESS))
        {
            Sine_state = 0U;
        }

        if (energy_mode == ENERGY_MODE_BIG)
        {
            big_energy_target_speed_rpm = energy_mechanism_get_target_speed(&g_energy_mechanism,
                                                                            Sine_state,
                                                                            rotation_direction,
                                                                            now_ms);
            small_energy_target_speed_rpm = 0;
            PID_moter1.error = (float)big_energy_target_speed_rpm -
                               motor_speed_filtered_rpm;
        }
        else
        {
            small_energy_target_speed_rpm = energy_mechanism_get_target_speed(&g_energy_mechanism,
                                                                              Sine_state,
                                                                              rotation_direction,
                                                                              now_ms);
            big_energy_target_speed_rpm = 0;
            PID_moter1.error = (float)small_energy_target_speed_rpm -
                               motor_speed_filtered_rpm;
        }
        ctrl_3508((int16_t)PID_coculate(&PID_moter1));
    }
    else
    {
        stop_all_motors();
    }

    /* 遥控器通道1（拨杆/摇杆上拨）触发：击中当前点亮装甲（上沿触发，避免连发） */
    uint8_t current_channel_state;
    if (channel[1] < 600U)
    {
        current_channel_state = 0U; // up
    }
    else if (channel[1] > 1400U)
    {
        current_channel_state = 2U; // down
    }
    else
    {
        current_channel_state = 1U; // mid
    }

    if (current_channel_state == 0U && last_channel_state != 0U)
    {
        if (energy_mode == ENERGY_MODE_SMALL)
        {
            uint8_t current_target = energy_mechanism_get_current_target(&g_energy_mechanism);
            if (current_target != 0xFFU)
            {
                energy_mechanism_register_hit(&g_energy_mechanism, current_target, now_ms);
            }
        }
        else if (energy_mode == ENERGY_MODE_BIG)
        {
            const uint8_t *active_pair = energy_mechanism_get_active_pair(&g_energy_mechanism);
            if (active_pair != NULL && active_pair[0] != BIG_ENERGY_INVALID_ARMOR)
            {
                uint8_t target_armor = active_pair[0];

                if (g_energy_mechanism.big_energy.state == BIG_ENERGY_STATE_WAIT_SECOND_HIT &&
                    g_energy_mechanism.big_energy.first_hit_armor < BIG_ENERGY_ARMOR_COUNT)
                {
                    uint8_t first_hit = g_energy_mechanism.big_energy.first_hit_armor;
                    uint8_t other = (active_pair[0] == first_hit) ? active_pair[1] : active_pair[0];
                    if (other < BIG_ENERGY_ARMOR_COUNT)
                    {
                        target_armor = other;
                    }
                }

                energy_mechanism_register_hit(&g_energy_mechanism, target_armor, now_ms);
            }
        }
    }

    last_channel_state = current_channel_state;

    send_light_frames(energy_mechanism_get_hit_state(&g_energy_mechanism));
		HAL_Delay(1);

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
  /** Initializes the CPU, AHB and APB busses clocks
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 6;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
  /** Initializes the CPU, AHB and APB busses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                              | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */

  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     tex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
