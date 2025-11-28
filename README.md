# Tilt Maze Project (STM32L476)

A FreeRTOS-based tilt maze game running on STM32L476 with joystick control, dual servos, buzzer, and I2C LCD.

## Overview
- Platform: STM32L476 (Cube HAL + FreeRTOS)
- Peripherals:
	- ADC1: Joystick X (`ADC_CHANNEL_5`), Y (`ADC_CHANNEL_6`)
	- TIM1 PWM: Servos on `CH1` (PA8) and `CH2` (PA9)
	- TIM3 PWM: Buzzer on `CH1`
	- I2C1: 16x2 LCD (PCF8574 backpack)
	- USART2: Logging (115200)
- Game Flow: Press button → countdown → play → victory sensor on `PC12` → buzzer tone → LCD shows status.

## Demo Video
[Click here to watch the demo video](https://drive.google.com/file/d/1iWeTChCcr7FjXhSzUb6nFg1-MdFsz41n/view?usp=sharing)

## Hardware Wiring
- Joystick: Connect X/Y outputs to ADC inputs used in code; 3.3V and GND.
- Servos: 5V supply; signals to PA8 (X) and PA9 (Y). Common GND with MCU.
- Buzzer: PWM from TIM3 CH1 to buzzer input; use driver if buzzer needs more current.
- LCD: I2C1 SCL/SDA to PCF8574; address defined as `LCD_ADDR` in `Core/Inc/lcd_i2c.h`.
- Victory Sensor: Goal sensor to `GPIOC PIN_12`.

## Build & Flash (STM32CubeIDE)
1. Open the workspace folder `TiltMazeProject/` in STM32CubeIDE.
2. Ensure `TiltMazeProject.ioc` loads without errors (peripheral config).
3. Build the `Debug` target and flash to your board.
4. On startup: servos center, UART prints, LCD initializes.

## How To Play
- Press the user button (`PC13`) to start.
- A short countdown runs, then the timer starts.
- Tilt the maze using the joystick; servos follow in real time.
- Reaching the goal triggers the victory sensor (`PC12`), plays a tone, and shows "You Win" on the LCD.

## Key Source Files
- `Core/Src/main.c`: Peripheral init, joystick read, servo control, buzzer tones.
- `Core/Src/freertos.c`: RTOS tasks (Joystick, Servo, Sensor, Buzzer, LCD, Game Manager).
- `Core/Src/lcd_i2c.c`: LCD driver (init, commands, print).
- `Core/Inc/app_shared.h`: Shared structs for joystick and victory state.
- `Core/Src/tim.c`, `Core/Src/gpio.c`, `Core/Src/adc.c`, `Core/Src/i2c.c`: HAL configs.

## Calibration
Joystick calibration values (`joy_cal`) live in `main.c`. Adjust `x/y_min`, `x/y_max`, and `x/y_neutral`, then rebuild.

## Troubleshooting
- No sound: Verify TIM3 PWM and buzzer wiring; check `play_tone()` uses PWM start/stop.
- LCD issues: Confirm `LCD_ADDR`, I2C wiring, and `LCD_Init()` sequence.
- Servo jitter: Common ground and adequate 5V supply are critical.
- Joystick unresponsive: Check ADC channels, wiring, and calibration ranges.

## Licenses
ST HAL and FreeRTOS licenses are included under `Drivers/` and `Middlewares/`.

 
