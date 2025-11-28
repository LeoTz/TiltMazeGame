/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "app_shared.h"
#include "lcd_i2c.h"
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
/* USER CODE BEGIN Variables */

// -------- Game State Defines --------
#define GAME_DURATION_SECONDS 120
#define COUNTDOWN_SECONDS 3

// -------- Game State Enum --------
typedef enum {
    STATE_WAIT_START = 0,
    STATE_COUNTDOWN,
    STATE_PLAYING,
    STATE_WIN,
    STATE_TIME_UP
} GameState_t;

// External handles from main.c
extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim1;
extern TIM_HandleTypeDef htim3;
extern UART_HandleTypeDef huart2;

// Global shared data - EXTERN declarations (defined in main.c)
extern JoystickData_t joystick_data;
extern Joystick_Calibration joy_cal;

// RTOS Handles
osMutexId_t joystickMutexHandle;
osMutexId_t gameStateMutexHandle;
// osMutexId_t lcdMutexHandle;

osSemaphoreId_t victorySemHandle;

// -------- Game State Variables --------
volatile GameState_t gameState = STATE_WAIT_START;
volatile uint32_t goalReached = 0;
volatile int gameTimer = GAME_DURATION_SECONDS;
volatile int countdownValue = 0;
volatile uint32_t buttonPressed = 0;
volatile int timeTaken = 0;  // in seconds

// RTOS Attributes
const osMutexAttr_t joystickMutex_attributes = {
  .name = "joystickMutex"
};

const osMutexAttr_t gameStateMutex_attributes = {
  .name = "gameStateMutex"
};

const osMutexAttr_t lcdMutex_attributes = {
  .name = "lcdMutex"
};

const osSemaphoreAttr_t victorySem_attributes = {
  .name = "victorySem"
};

// Task Handles
osThreadId_t JoystickTaskHandle;
osThreadId_t ServoTaskHandle;
osThreadId_t VictorySensorTaskHandle;
osThreadId_t BuzzerTaskHandle;
osThreadId_t LCDTaskHandle;
osThreadId_t GameManagerTaskHandle;

// Task Attributes
const osThreadAttr_t JoystickTask_attributes = {
  .name = "JoystickTask",
  .priority = (osPriority_t) osPriorityHigh,
  .stack_size = 256 * 4
};

const osThreadAttr_t ServoTask_attributes = {
  .name = "ServoTask",
  .priority = (osPriority_t) osPriorityAboveNormal,
  .stack_size = 256 * 4
};

const osThreadAttr_t VictorySensorTask_attributes = {
  .name = "VictorySensorTask",
  .priority = (osPriority_t) osPriorityNormal,
  .stack_size = 256 * 4
};

const osThreadAttr_t BuzzerTask_attributes = {
  .name = "BuzzerTask",
  .priority = (osPriority_t) osPriorityNormal,
  .stack_size = 256 * 4
};

const osThreadAttr_t LCDTask_attributes = {
  .name = "LCDTask",
  .priority = (osPriority_t) osPriorityBelowNormal,
  .stack_size = 512 * 4
};

const osThreadAttr_t GameManagerTask_attributes = {
  .name = "GameManagerTask",
  .priority = (osPriority_t) osPriorityHigh,
  .stack_size = 512 * 4
};

uint32_t Read_ADC2_Channel(uint32_t channel)
{
   ADC_ChannelConfTypeDef sConfig = {0};
   sConfig.Channel = channel;
   sConfig.Rank = ADC_REGULAR_RANK_1;
   sConfig.SamplingTime = ADC_SAMPLETIME_47CYCLES_5;
   HAL_ADC_ConfigChannel(&hadc2, &sConfig);
   HAL_ADC_Start(&hadc2);
   HAL_ADC_PollForConversion(&hadc2, HAL_MAX_DELAY);
   return HAL_ADC_GetValue(&hadc2);
}

/* USER CODE END Variables */
/* Definitions for defaultTask */
//osThreadId_t defaultTaskHandle;
//const osThreadAttr_t defaultTask_attributes = {
//  .name = "defaultTask",
//  .stack_size = 128 * 4,
//  .priority = (osPriority_t) osPriorityNormal,
//};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

// Task function prototypes
void StartJoystickTask(void *argument);
void StartServoTask(void *argument);
void StartVictorySensorTask(void *argument);
void StartBuzzerTask(void *argument);
void StartLCDTask(void *argument);
void StartGameManagerTask(void *argument);

// External function declarations from main.c
extern uint32_t Read_ADC_Channel(uint32_t channel);
extern void Read_Calibrated_Joystick(int32_t *x_out, int32_t *y_out);
extern uint32_t Map_to_Servo_Angle_Limited(int32_t joystick_percent);
extern void Set_Servo_X_Angle(uint32_t angle);
extern void Set_Servo_Y_Angle(uint32_t angle);
extern void play_victory_tone(void);

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */

  joystickMutexHandle = osMutexNew(&joystickMutex_attributes);
  gameStateMutexHandle = osMutexNew(&gameStateMutex_attributes);
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */

  victorySemHandle = osSemaphoreNew(1, 0, &victorySem_attributes);

  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  // defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */

  JoystickTaskHandle = osThreadNew(StartJoystickTask, NULL, &JoystickTask_attributes);
  if(JoystickTaskHandle == NULL)
  {
	  char msg[] = "Joystick Task Creation failed.\r\n";
	  HAL_UART_Transmit(&huart2, (uint8_t*)msg, strlen(msg), 100);
  }
  ServoTaskHandle = osThreadNew(StartServoTask, NULL, &ServoTask_attributes);
  if(ServoTaskHandle == NULL)
  {
	  char msg[] = "Servo Task Creation failed.\r\n";
	  HAL_UART_Transmit(&huart2, (uint8_t*)msg, strlen(msg), 100);
  }
  VictorySensorTaskHandle = osThreadNew(StartVictorySensorTask, NULL, &VictorySensorTask_attributes);
  if(VictorySensorTaskHandle == NULL)
  {
	  char msg[] = "Sensor Task Creation failed.\r\n";
	  HAL_UART_Transmit(&huart2, (uint8_t*)msg, strlen(msg), 100);
  }
  BuzzerTaskHandle = osThreadNew(StartBuzzerTask, NULL, &BuzzerTask_attributes);
  if(BuzzerTaskHandle == NULL)
  {
	  char msg[] = "Buzzer Task Creation failed.\r\n";
	  HAL_UART_Transmit(&huart2, (uint8_t*)msg, strlen(msg), 100);
  }

  LCDTaskHandle = osThreadNew(StartLCDTask, NULL, &LCDTask_attributes);
  if(LCDTaskHandle == NULL) {
    char msg[] = "LCD Task Creation failed.\r\n";
    HAL_UART_Transmit(&huart2, (uint8_t*)msg, strlen(msg), 100);
  }

  GameManagerTaskHandle = osThreadNew(StartGameManagerTask, NULL, &GameManagerTask_attributes);
  if(GameManagerTaskHandle == NULL) {
    char msg[] = "Game Manager Task Creation failed.\r\n";
    HAL_UART_Transmit(&huart2, (uint8_t*)msg, strlen(msg), 100);
  }

  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
//  /* Infinite loop */
//  for(;;)
//  {
//    printf("Hello World!\r\n");
//    osDelay(100);
//  }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

int __io_putchar(int ch)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
    return ch;
}

// Task 1: Read joystick values continuously
void StartJoystickTask(void *argument)
{
    for(;;) {
        // Only read joystick when game is actively playing
        osMutexAcquire(gameStateMutexHandle, osWaitForever);
        uint8_t game_active = (gameState == STATE_PLAYING);
        osMutexRelease(gameStateMutexHandle);

        if (game_active)
        {
            int32_t joy_x, joy_y;

            // Read and calibrate joystick
            Read_Calibrated_Joystick(&joy_x, &joy_y);

            // Map to servo angles
            uint32_t servo_x_angle = Map_to_Servo_Angle_Limited(joy_x);
            uint32_t servo_y_angle = Map_to_Servo_Angle_Limited(joy_y);

            // Update shared data with mutex protection
            osMutexAcquire(joystickMutexHandle, osWaitForever);
            joystick_data.x_percent = joy_x;
            joystick_data.y_percent = joy_y;
            joystick_data.servo_x_angle = servo_x_angle;
            joystick_data.servo_y_angle = servo_y_angle;
            osMutexRelease(joystickMutexHandle);
        }
        osDelay(50); // Read joystick at ~20Hz
    }
}

// Task 2: Control servos based on joystick input
void StartServoTask(void *argument)
{
	uint8_t current_x = 90;
	uint8_t current_y = 90;

	const float smoothing = 0.1f; // closer to 1 is faster, closer to 0 is smoother

    for(;;) {
        // Only control servos when game is actively playing
        osMutexAcquire(gameStateMutexHandle, osWaitForever);
        uint8_t game_active = (gameState == STATE_PLAYING);
        osMutexRelease(gameStateMutexHandle);

        uint8_t target_x = 90;
        uint8_t target_y = 90;

        if (game_active) {
            // Get joystick data with mutex protection
            osMutexAcquire(joystickMutexHandle, osWaitForever);
            target_x = joystick_data.servo_x_angle;
            target_y = joystick_data.servo_y_angle;
            osMutexRelease(joystickMutexHandle);

            // Smooth interpolation
            current_x = current_x + smoothing * (target_x - current_x);
            current_y = current_y + smoothing * (target_y - current_y);

            // Apply to servos
            Set_Servo_X_Angle((uint8_t) current_x);
            Set_Servo_Y_Angle((uint8_t) current_y);

        } else {
            // Game not active - center servos for safety
            Set_Servo_X_Angle(90);
            Set_Servo_Y_Angle(90);
        }

        osDelay(20); // Update servos at 50Hz
    }
}

void StartVictorySensorTask(void *argument)
{
    static uint32_t last_sensor_time = 0;

    for(;;) {
        uint32_t current_time = HAL_GetTick();

        // Only check sensor when game is playing and goal not yet reached
        osMutexAcquire(gameStateMutexHandle, osWaitForever);
        uint8_t game_active = (gameState == STATE_PLAYING);
        uint8_t already_won = goalReached;
        osMutexRelease(gameStateMutexHandle);

        if (game_active && !already_won) {
            // Read photoresistor sensor
        	unsigned long value = Read_ADC2_Channel(ADC_CHANNEL_1);
            if (value < 1600) {
                // Debounce check - only trigger if 500ms have passed since last detection
                if ((current_time - last_sensor_time) > 500) {
                    // Set goal reached flag
                    osMutexAcquire(gameStateMutexHandle, osWaitForever);
                    char msg[64];
                    sprintf(msg, "ADC: %lu\r\n", (unsigned long) value);
                    HAL_UART_Transmit(&huart2, (uint8_t *)msg, strlen(msg), HAL_MAX_DELAY);
                    goalReached = 1;
                    osMutexRelease(gameStateMutexHandle);

                    // Signal buzzer task to play victory tone
                    osSemaphoreRelease(victorySemHandle);

                    last_sensor_time = current_time;
                }
            }
        }
        osDelay(80); // Check sensor at 12.5Hz
    }
}

// Task 4: Handle buzzer victory tone
void StartBuzzerTask(void *argument)
{
    for(;;)
    {
        // Wait for victory signal
        if (osSemaphoreAcquire(victorySemHandle, osWaitForever) == osOK)
        {
            // Play victory tone (blocking call)
            play_victory_tone();
        }

        osDelay(10);
    }
}

// Task 5: Update LCD display
void StartLCDTask(void *argument) {
    char buf[32];
    LCD_Init();
    for (;;) {
        osMutexAcquire(gameStateMutexHandle, osWaitForever);
        GameState_t currentState = gameState;
        int currentTimer = gameTimer;
        int countdown = countdownValue;
        osMutexRelease(gameStateMutexHandle);

        static GameState_t lastState = -1;
        if (currentState != lastState) {
            LCD_Clear();
            lastState = currentState;
        }
        LCD_SetCursor(0, 0);

        switch (currentState) {
            case STATE_WAIT_START:
                LCD_Print("Press to Start");
                break;

            case STATE_COUNTDOWN:
                snprintf(buf, sizeof(buf), "Starting: %d", countdown);
                LCD_Print(buf);
                break;

            case STATE_PLAYING:
            	LCD_Clear();
                snprintf(buf, sizeof(buf), "Time: %02ds", currentTimer);
                LCD_Print(buf);
                break;

            case STATE_WIN:
                LCD_Print("*** YOU WIN! ***");
                LCD_SetCursor(1, 0);
                char buf[32];
                int minutes = timeTaken / 60;
                int seconds = timeTaken % 60;
                snprintf(buf, sizeof(buf), "Time: %02d:%02d", minutes, seconds);
                LCD_Print(buf);
                break;

            case STATE_TIME_UP:
                LCD_Print("Time's Up!");
                LCD_SetCursor(1, 0);
                LCD_Print("Try Again!");
                break;

            default:
                LCD_Print("Ready");
                break;
        }

        // osMutexRelease(lcdMutexHandle);
        osDelay(200); // Update LCD at ~5Hz
    }
}

// Task 6: Game Manager - Main game state machine
void StartGameManagerTask(void *argument) {
    for (;;) {
        // Wait for button press in WAIT_START state
        while (buttonPressed == 0) {
            osDelay(50);
        }

        // Clear button press flag
        buttonPressed = 0;

        // === COUNTDOWN PHASE ===
        osMutexAcquire(gameStateMutexHandle, osWaitForever);
        gameState = STATE_COUNTDOWN;
        osMutexRelease(gameStateMutexHandle);

        for (int i = COUNTDOWN_SECONDS; i > 0; --i) {
            osMutexAcquire(gameStateMutexHandle, osWaitForever);
            countdownValue = i;
            osMutexRelease(gameStateMutexHandle);
            osDelay(1000);
        }

        // === START GAME ===
        osMutexAcquire(gameStateMutexHandle, osWaitForever);
        gameState = STATE_PLAYING;
        goalReached = 0;  // Clear goal flag
        gameTimer = GAME_DURATION_SECONDS;
        osMutexRelease(gameStateMutexHandle);

        // === GAME LOOP ===
        while (1) {
            osDelay(1000); // 1s tick

            osMutexAcquire(gameStateMutexHandle, osWaitForever);

            // Check if goal reached first
            if (goalReached) {
            	// Calculate time taken
            	timeTaken = GAME_DURATION_SECONDS - gameTimer;
                gameState = STATE_WIN;
                osMutexRelease(gameStateMutexHandle);
                break;
            }

            // Decrement timer and check for timeout
            gameTimer--;
            if (gameTimer <= 0) {
                gameState = STATE_TIME_UP;
                osMutexRelease(gameStateMutexHandle);
                break;
            }

            osMutexRelease(gameStateMutexHandle);
        }

        // === END GAME - Display result for 5 seconds ===
        osDelay(5000);

        // Return to WAIT_START state
        osMutexAcquire(gameStateMutexHandle, osWaitForever);
        gameState = STATE_WAIT_START;
        goalReached = 0;  // Reset for next game
        osMutexRelease(gameStateMutexHandle);
    }
}

// GPIO External Interrupt Callback (for button press)
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
    if (GPIO_Pin == GPIO_PIN_6) {
        // Check if in WAIT_START state (non-blocking)
    	if (gameState == STATE_WAIT_START) {
    		buttonPressed = 1;
    	}
    }
}
/* USER CODE END Application */

