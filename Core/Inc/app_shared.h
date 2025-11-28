/* Inc/app_shared.h */
#ifndef APP_SHARED_H
#define APP_SHARED_H

#include <stdint.h>

/* Data structures for shared data */
typedef struct {
    int32_t x_percent;
    int32_t y_percent;
    uint32_t servo_x_angle;
    uint32_t servo_y_angle;
} JoystickData_t;

typedef struct {
    uint32_t x_min;
    uint32_t x_max;
    uint32_t y_min;
    uint32_t y_max;
    uint32_t x_neutral;
    uint32_t y_neutral;
} Joystick_Calibration;

/* Global variables (defined in main.c) */
extern JoystickData_t joystick_data;
extern Joystick_Calibration joy_cal;

/* External peripheral handles (defined elsewhere by CubeMX) */
#include "adc.h"
#include "tim.h"
#include "usart.h"
extern ADC_HandleTypeDef hadc1;
extern ADC_HandleTypeDef hadc2;
extern TIM_HandleTypeDef htim1;
extern TIM_HandleTypeDef htim3;
extern UART_HandleTypeDef huart2;

#endif /* APP_SHARED_H */
