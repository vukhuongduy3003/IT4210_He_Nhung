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
#include "7seg.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef struct
{
    uint8_t raw;
    uint8_t stable;
    uint32_t changedAt;
} ButtonState;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

// Thoi gian dem nguoc, tinh bang giay
uint32_t remainingSeconds = 0;

// Trang thai dong ho
uint8_t running = 0;
uint8_t alarmActive = 0;

// Cac bien quan ly thoi gian
uint32_t lastSecond = 0;
uint32_t lastScan = 0;
uint32_t alarmStart = 0;

// Trang thai hai nut bam
ButtonState buttonUp = {0};
ButtonState buttonDown = {0};

// Xu ly bam dup
uint8_t waitingDoubleClick = 0;
uint32_t firstPressTime = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

uint8_t CheckButton(GPIO_TypeDef *port,
                    uint16_t pin,
                    ButtonState *button)
{
    uint32_t now = HAL_GetTick();

    uint8_t current =
        (HAL_GPIO_ReadPin(port, pin)
         == GPIO_PIN_SET);

    if (current != button->raw)
    {
        button->raw = current;
        button->changedAt = now;
    }

    // Chong doi nut bam 30ms
    if (now - button->changedAt >= 30)
    {
        if (button->stable != button->raw)
        {
            button->stable = button->raw;

            if (button->stable == 1)
            {
                return 1;
            }
        }
    }

    return 0;
}

void HandleButtons(void)
{
    uint32_t now = HAL_GetTick();

    uint8_t up = CheckButton(
        GPIOA, GPIO_PIN_0, &buttonUp);

    uint8_t down = CheckButton(
        GPIOD, GPIO_PIN_8, &buttonDown);

    // Khong cai dat khi dang dem
    // hoac dang bao het gio
    if (running == 1 || alarmActive == 1)
    {
        waitingDoubleClick = 0;
        return;
    }

    // Qua 300ms ma khong bam lan hai
    // thi xac dinh la bam don
    if (waitingDoubleClick == 1)
    {
        if (now - firstPressTime >= 300)
        {
            waitingDoubleClick = 0;

            if (remainingSeconds < 5940)
            {
                remainingSeconds += 60;
            }
        }
    }

    // Nut B1: tang phut hoac bam dup
    if (up == 1)
    {
        if (waitingDoubleClick == 1)
        {
            // Da nhan du 2 lan bam
            waitingDoubleClick = 0;

            if (remainingSeconds > 0)
            {
                running = 1;
                lastSecond = now;
            }
        }
        else
        {
            // Lan bam dau tien
            waitingDoubleClick = 1;
            firstPressTime = now;
        }
    }

    // Nut B2: giam 1 phut
    if (down == 1 && running == 0)
    {
        if (remainingSeconds >= 60)
        {
            remainingSeconds -= 60;
        }
        else
        {
            remainingSeconds = 0;
        }
    }
}

void CountdownTask(void)
{
    uint32_t now = HAL_GetTick();

    if (running == 1)
    {
        if (now - lastSecond >= 1000)
        {
            uint32_t elapsedSeconds =
                (now - lastSecond) / 1000;

            lastSecond += elapsedSeconds * 1000;

            if (remainingSeconds > elapsedSeconds)
            {
                remainingSeconds -= elapsedSeconds;
            }
            else
            {
                remainingSeconds = 0;
                running = 0;

                // Kich hoat bao het gio
                alarmActive = 1;
                alarmStart = now;
            }
        }
    }
}

void AlarmTask(void)
{
    if (alarmActive == 1)
    {
        uint32_t elapsed =
            HAL_GetTick() - alarmStart;

        if (elapsed >= 5000)
        {
            HAL_GPIO_WritePin(GPIOG,
                GPIO_PIN_13, GPIO_PIN_RESET);

            alarmActive = 0;
        }
        else
        {
            if ((elapsed / 500) % 2 == 0)
            {
                HAL_GPIO_WritePin(GPIOG,
                    GPIO_PIN_13, GPIO_PIN_SET);
            }
            else
            {
                HAL_GPIO_WritePin(GPIOG,
                    GPIO_PIN_13, GPIO_PIN_RESET);
            }
        }
    }
}

void DisplayTask(void)
{
    uint32_t now = HAL_GetTick();

    if (now - lastScan >= 2)
    {
        lastScan = now;

        int minutes = remainingSeconds / 60;
        int seconds = remainingSeconds % 60;

        int value = minutes * 100 + seconds;

        Set7SegDisplayValue(value);

        Run7SegDisplay();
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
  /* USER CODE BEGIN 2 */
  Set7SegDisplayValue(0);

  HAL_GPIO_WritePin(GPIOG,
      GPIO_PIN_13, GPIO_PIN_RESET);

  lastScan = HAL_GetTick() - 2U;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
      HandleButtons();
      CountdownTask();
      AlarmTask();
      DisplayTask();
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
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_8|GPIO_PIN_9|GPIO_PIN_10|GPIO_PIN_11
                          |GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOG, GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_5, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOG, GPIO_PIN_13|GPIO_PIN_14, GPIO_PIN_RESET);

  /*Configure GPIO pin : PA0 */
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PE8 PE9 PE10 PE11
                           PE12 PE13 PE14 PE15 */
  GPIO_InitStruct.Pin = GPIO_PIN_8|GPIO_PIN_9|GPIO_PIN_10|GPIO_PIN_11
                          |GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pin : PD8 */
  GPIO_InitStruct.Pin = GPIO_PIN_8;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pins : PG2 PG3 PG4 PG5
                           PG13 PG14 */
  GPIO_InitStruct.Pin = GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_5
                          |GPIO_PIN_13|GPIO_PIN_14;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);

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
