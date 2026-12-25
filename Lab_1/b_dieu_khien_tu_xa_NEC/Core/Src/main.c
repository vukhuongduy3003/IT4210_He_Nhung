/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "lcd.h"
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define KEY_OK      0x100
#define KEY_1       0x101
#define KEY_2       0x102
#define KEY_3       0x103
#define KEY_4       0x104

#define LED_DELAY   200
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
TIM_HandleTypeDef htim6;

/* USER CODE BEGIN PV */

// Cac bien giai ma NEC
static volatile uint16_t ir_ticks = 0;
static uint8_t ir_receiving = 0;
static uint8_t ir_bit_count = 0;

static uint8_t ir_data[4];

static volatile uint8_t irda_cmd[4];
static volatile uint8_t command_ok = 0;

// Cac bien dieu khien LED
static uint8_t LED_Value = 0;
static uint8_t LED_Mode = 0;
static uint8_t LED_Step = 0;
static uint8_t LED_Cycle = 0;

static uint32_t LED_LastTick = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM6_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void DisplayLEDs(uint8_t value)
{
    LED_Value = value;

    for (uint8_t i = 0; i < 8; i++)
    {
        HAL_GPIO_WritePin(
            GPIOE,
            (uint16_t)(GPIO_PIN_8 << i),
            (value & (1U << i)) ?
                GPIO_PIN_SET : GPIO_PIN_RESET
        );
    }
}

void StartEffect(uint8_t mode)
{
    LED_Mode = mode;
    LED_Step = 0;
    LED_Cycle = 0;

    LED_LastTick = HAL_GetTick() - LED_DELAY;

    DisplayLEDs(0x00);
}

void RunEffect(void)
{
    static const uint8_t effect1[] =
    {
        0x01, 0x02, 0x04, 0x08,
        0x10, 0x20, 0x40, 0x80,
        0x00
    };

    static const uint8_t effect2[] =
    {
        0x80, 0x40, 0x20, 0x10,
        0x08, 0x04, 0x02, 0x01,
        0x00
    };

    static const uint8_t effect3[] =
    {
        0xFF, 0x00
    };

    static const uint8_t effect4[] =
    {
        0x81, 0x42, 0x24, 0x18,
        0x18, 0x24, 0x42, 0x81,
        0x00
    };

    const uint8_t *pattern;
    uint8_t length;

    if (LED_Mode == 0)
        return;

    if (HAL_GetTick() - LED_LastTick < LED_DELAY)
        return;

    LED_LastTick = HAL_GetTick();

    switch (LED_Mode)
    {
        case 1:
            pattern = effect1;
            length = sizeof(effect1);
            break;

        case 2:
            pattern = effect2;
            length = sizeof(effect2);
            break;

        case 3:
            pattern = effect3;
            length = sizeof(effect3);
            break;

        case 4:
            pattern = effect4;
            length = sizeof(effect4);
            break;

        default:
            return;
    }

    DisplayLEDs(pattern[LED_Step]);

    LED_Step++;

    if (LED_Step >= length)
    {
        LED_Step = 0;
        LED_Cycle++;

        if (LED_Cycle >= 2)
        {
            LED_Mode = 0;
            DisplayLEDs(0x00);
        }
    }
}

void HAL_TIM_PeriodElapsedCallback(
    TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM6)
    {
        if (ir_ticks < 60000)
        {
            ir_ticks++;
        }
    }
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin != GPIO_PIN_5)
        return;

    uint16_t time = ir_ticks;

    ir_ticks = 0;

    // Phat hien Start: 13.5 ms
    if (time >= 120 && time <= 150)
    {
        ir_receiving = 1;
        ir_bit_count = 0;

        for (uint8_t i = 0; i < 4; i++)
        {
            ir_data[i] = 0;
        }

        return;
    }

    if (ir_receiving == 0)
        return;

    uint8_t bit;

    // Bit 0: khoang 1.125 ms
    if (time >= 8 && time <= 15)
    {
        bit = 0;
    }

    // Bit 1: khoang 2.25 ms
    else if (time >= 18 && time <= 27)
    {
        bit = 1;
    }

    // Tin hieu khong hop le
    else
    {
        ir_receiving = 0;
        ir_bit_count = 0;
        return;
    }

    // Luu bit theo thu tu LSB first
    if (bit == 1)
    {
        ir_data[ir_bit_count / 8] |=
            (1U << (ir_bit_count % 8));
    }

    ir_bit_count++;

    // Da nhan du 32 bit
    if (ir_bit_count == 32)
    {
        ir_receiving = 0;

        // Kiem tra cac byte bu
        if (((ir_data[0] ^ ir_data[1]) == 0xFF)
            &&
            ((ir_data[2] ^ ir_data[3]) == 0xFF))
        {
            if (command_ok == 0)
            {
                for (uint8_t i = 0; i < 4; i++)
                {
                    irda_cmd[i] = ir_data[i];
                }

                command_ok = 1;
            }
        }
    }
}

void ProcessCommand(void)
{
    uint8_t data[4];
    char lcd_buffer[17];

    if (command_ok == 0)
        return;

    // Sao chep du lieu an toan tu ngat
    __disable_irq();

    for (uint8_t i = 0; i < 4; i++)
    {
        data[i] = irda_cmd[i];
    }

    command_ok = 0;

    __enable_irq();

    // Chuyen 4 byte sang chuoi HEX
    snprintf(lcd_buffer, sizeof(lcd_buffer),
             "%02X %02X %02X %02X",
             (unsigned int)data[0],
             (unsigned int)data[1],
             (unsigned int)data[2],
             (unsigned int)data[3]);

    // Xoa du lieu cu
    LCD_Send_Command(0x01);
    HAL_Delay(2);

    // Hien thi dong 1
    LCD_Send_Command(0x80);
    LCD_Write_String("NEC CODE:");

    // Hien thi dong 2
    LCD_Send_Command(0xC0);
    LCD_Write_String(lcd_buffer);

    // Xu ly byte Command
    switch ((uint16_t)data[2])
    {
        case KEY_OK:
            HAL_GPIO_TogglePin(
                GPIOG, GPIO_PIN_14);
            break;

        case KEY_1:
            StartEffect(1);
            break;

        case KEY_2:
            StartEffect(2);
            break;

        case KEY_3:
            StartEffect(3);
            break;

        case KEY_4:
            StartEffect(4);
            break;

        default:
            break;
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
  MX_TIM6_Init();
  /* USER CODE BEGIN 2 */
  HAL_Delay(40);

  LCD_init();

  LCD_Send_Command(0x01);
  HAL_Delay(2);

  LCD_Send_Command(0x0C);
  LCD_Send_Command(0x80);

  LCD_Write_String("NEC REMOTE");

  LCD_Send_Command(0xC0);
  LCD_Write_String("Waiting...");

  DisplayLEDs(0x00);

  HAL_GPIO_WritePin(
      GPIOG,
      GPIO_PIN_14,
      GPIO_PIN_RESET
  );

  HAL_TIM_Base_Start_IT(&htim6);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	ProcessCommand();

	RunEffect();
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

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 180;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Activate the Over-Drive mode
  */
  if (HAL_PWREx_EnableOverDrive() != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM6 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM6_Init(void)
{

  /* USER CODE BEGIN TIM6_Init 0 */

  /* USER CODE END TIM6_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM6_Init 1 */

  /* USER CODE END TIM6_Init 1 */
  htim6.Instance = TIM6;
  htim6.Init.Prescaler = 89;
  htim6.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim6.Init.Period = 99;
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim6) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim6, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM6_Init 2 */

  /* USER CODE END TIM6_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_8|GPIO_PIN_9|GPIO_PIN_10|GPIO_PIN_11
                          |GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_8|GPIO_PIN_9|GPIO_PIN_10|GPIO_PIN_11
                          |GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOG, GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_13
                          |GPIO_PIN_14, GPIO_PIN_RESET);

  /*Configure GPIO pins : PE8 PE9 PE10 PE11
                           PE12 PE13 PE14 PE15 */
  GPIO_InitStruct.Pin = GPIO_PIN_8|GPIO_PIN_9|GPIO_PIN_10|GPIO_PIN_11
                          |GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pins : PD8 PD9 PD10 PD11
                           PD12 PD13 PD14 PD15 */
  GPIO_InitStruct.Pin = GPIO_PIN_8|GPIO_PIN_9|GPIO_PIN_10|GPIO_PIN_11
                          |GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pins : PG2 PG3 PG4 PG13
                           PG14 */
  GPIO_InitStruct.Pin = GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_13
                          |GPIO_PIN_14;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);

  /*Configure GPIO pin : PG5 */
  GPIO_InitStruct.Pin = GPIO_PIN_5;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI9_5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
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
