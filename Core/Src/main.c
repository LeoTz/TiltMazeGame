/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"
#include "adc.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "app_shared.h"
#include "lcd_i2c.h"
#include <math.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

// Global shared data
JoystickData_t joystick_data;
// VictoryState_t victory_state;
Joystick_Calibration joy_cal = {
    .x_min = 970,      .x_max = 3020,
    .y_min = 0,        .y_max = 4035,
    .x_neutral = 1970, .y_neutral = 1970
};

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void PeriphCommonClock_Config(void);
void MX_FREERTOS_Init(void);
/* USER CODE BEGIN PFP */

// Function declarations that will be used by FreeRTOS tasks
uint32_t Read_ADC_Channel(uint32_t channel);
void Read_Calibrated_Joystick(int32_t *x_out, int32_t *y_out);
uint32_t Map_to_Servo_Angle_Limited(int32_t joystick_percent);
void Set_Servo_X_Angle(uint32_t angle);
void Set_Servo_Y_Angle(uint32_t angle);
void play_victory_tone(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

uint32_t Read_ADC_Channel(uint32_t channel)
{
   ADC_ChannelConfTypeDef sConfig = {0};
   sConfig.Channel = channel;
   sConfig.Rank = ADC_REGULAR_RANK_1;
   sConfig.SamplingTime = ADC_SAMPLETIME_47CYCLES_5;
   HAL_ADC_ConfigChannel(&hadc1, &sConfig);
   HAL_ADC_Start(&hadc1);
   HAL_ADC_PollForConversion(&hadc1, HAL_MAX_DELAY);
   return HAL_ADC_GetValue(&hadc1);
}

void Read_Calibrated_Joystick(int32_t *x_out, int32_t *y_out)
{
    uint32_t raw_x, raw_y;

    raw_x = Read_ADC_Channel(ADC_CHANNEL_5);
    raw_y = Read_ADC_Channel(ADC_CHANNEL_6);

    int32_t x_range_positive = joy_cal.x_max - joy_cal.x_neutral;
    int32_t x_range_negative = joy_cal.x_neutral - joy_cal.x_min;
    int32_t y_range_positive = joy_cal.y_max - joy_cal.y_neutral;
    int32_t y_range_negative = joy_cal.y_neutral - joy_cal.y_min;

    if (raw_x >= joy_cal.x_neutral) {
        *x_out = (int32_t)((raw_x - joy_cal.x_neutral) * 100) / x_range_positive;
    } else {
        *x_out = (int32_t)((raw_x - joy_cal.x_neutral) * 100) / x_range_negative;
    }

    if (raw_y >= joy_cal.y_neutral) {
        *y_out = (int32_t)((raw_y - joy_cal.y_neutral) * 100) / y_range_positive;
    } else {
        *y_out = (int32_t)((raw_y - joy_cal.y_neutral) * 100) / y_range_negative;
    }

    *x_out = (*x_out > 100) ? 100 : (*x_out < -100) ? -100 : *x_out;
    *y_out = (*y_out > 100) ? 100 : (*y_out < -100) ? -100 : *y_out;

    // Cross-axis compensation
    int32_t original_x = *x_out;
    int32_t original_y = *y_out;

//    if (abs(original_x) > 70 && abs(original_y) < 30) {
//        *y_out = 0;
//    }
//    else if (abs(original_y) > 70 && abs(original_x) < 30) {
//        *x_out = 0;
//    }
//    else if (abs(original_x) > 40 && abs(original_y) > 40) {
//        if (abs(original_x) > abs(original_y)) {
//            *y_out = (original_y * 30) / 100;
//        } else {
//            *x_out = (original_x * 30) / 100;
//        }
//    }
    float mag = sqrtf(original_x * original_x + original_y * original_y);

    if (mag > 100.0f) {
         float scale = 100.0f / mag;
         original_x *= scale;
         original_y *= scale;
    }

    if (fabsf(original_x) < 5) original_x = 0;
    if (fabsf(original_y) < 5) original_y = 0;

    *x_out = (int32_t) original_x;
    *y_out = (int32_t) original_y;
}

uint32_t Map_to_Servo_Angle_Limited(int32_t joystick_percent)
{
    return (uint32_t)((joystick_percent + 100) * 120) / 200 + 30;
}

void Set_Servo_X_Angle(uint32_t angle)
{
    // Constrain angle to 0-180 degrees for safety
    if (angle > 180) angle = 180;

    // Convert angle to PWM pulse width in timer ticks
    // Servo: 0° = 1ms, 180° = 2ms pulse width
    // Assuming 50Hz frequency (20ms period)
    uint32_t timer_period = __HAL_TIM_GET_AUTORELOAD(&htim1);
    uint32_t min_pulse = (timer_period * 1) / 20;  // 1ms in ticks
    uint32_t max_pulse = (timer_period * 2) / 20;  // 2ms in ticks

    // Map angle to pulse width
    uint32_t pulse_width = min_pulse + ((angle * (max_pulse - min_pulse)) / 180);

    // Set PWM compare value for TIM1_CH1 (PA8)
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, pulse_width);
}


void Set_Servo_Y_Angle(uint32_t angle)
{
    // Constrain angle to 0-180 degrees for safety
    if (angle > 180) angle = 180;

    // Convert angle to PWM pulse width in timer ticks
    uint32_t timer_period = __HAL_TIM_GET_AUTORELOAD(&htim1);
    uint32_t min_pulse = (timer_period * 1) / 20;  // 1ms in ticks
    uint32_t max_pulse = (timer_period * 2) / 20;  // 2ms in ticks

    // Map angle to pulse width
    uint32_t pulse_width = min_pulse + ((angle * (max_pulse - min_pulse)) / 180);

    // Set PWM compare value for TIM1_CH2 (PA9)
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, pulse_width);
}

void play_tone(uint32_t freq, uint32_t duration_ms)
{
   uint32_t timer_clk = 1000000;
   uint32_t period = timer_clk / freq;
   __HAL_TIM_SET_AUTORELOAD(&htim3, period - 1);
   __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, period / 4);
   osDelay(duration_ms);  // Use osDelay instead of HAL_Delay for FreeRTOS
   __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 0);
   osDelay(30);
}

void play_victory_tone(void)
{
    play_tone(523, 300);
    play_tone(587, 300);
    play_tone(659, 300);
    play_tone(698, 300);
    play_tone(784, 500);
    osDelay(200);
    play_tone(659, 200);
    play_tone(784, 200);
    play_tone(988, 600);
    osDelay(300);
    play_tone(1047, 400);
    play_tone(1175, 400);
    play_tone(1319, 800);
}

void I2C_Scan(void){
	char msg[32];
	HAL_UART_Transmit(&huart2, (uint8_t *)"Scanning \r\n", 11, HAL_MAX_DELAY);
	for(uint8_t i=1; i<128; i++){
		if(HAL_I2C_IsDeviceReady(&hi2c1, (i<<1), 1, 50)==HAL_OK){
			sprintf(msg, "Device found at 0x%02X\r\n", i);
			HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), HAL_MAX_DELAY);
		}
	}
	HAL_UART_Transmit(&huart2, (uint8_t *)"Scan complete \r\n",16, HAL_MAX_DELAY);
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

  /* Configure the peripherals common clocks */
  PeriphCommonClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART2_UART_Init();
  MX_I2C1_Init();
  MX_ADC1_Init();
  MX_TIM1_Init();
  MX_TIM3_Init();
  MX_ADC2_Init();
  /* USER CODE BEGIN 2 */

  // Test UART first
  const char *msg = "Pre-RTOS: Starting System...\r\n";
  HAL_UART_Transmit(&huart2, (uint8_t*)msg, strlen(msg), HAL_MAX_DELAY);

  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);

  HAL_ADC_Start(&hadc1);
  HAL_ADC_Start(&hadc2);

//  victory_state.victory_detected = 0;
//  victory_state.playing_victory = 0;
//  victory_state.joystick_enabled = 1; // Start with joystick enabled

  // Center servos at startup
  Set_Servo_X_Angle(90);
  Set_Servo_Y_Angle(90);

  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();  /* Call init function for freertos objects (in cmsis_os2.c) */
  MX_FREERTOS_Init();

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */

  while (1)
  {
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
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 10;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief Peripherals Common Clock Configuration
  * @retval None
  */
void PeriphCommonClock_Config(void)
{
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the peripherals clock
  */
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCCLKSOURCE_PLLSAI1;
  PeriphClkInit.PLLSAI1.PLLSAI1Source = RCC_PLLSOURCE_HSI;
  PeriphClkInit.PLLSAI1.PLLSAI1M = 1;
  PeriphClkInit.PLLSAI1.PLLSAI1N = 8;
  PeriphClkInit.PLLSAI1.PLLSAI1P = RCC_PLLP_DIV7;
  PeriphClkInit.PLLSAI1.PLLSAI1Q = RCC_PLLQ_DIV2;
  PeriphClkInit.PLLSAI1.PLLSAI1R = RCC_PLLR_DIV2;
  PeriphClkInit.PLLSAI1.PLLSAI1ClockOut = RCC_PLLSAI1_ADC1CLK;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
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
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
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
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
