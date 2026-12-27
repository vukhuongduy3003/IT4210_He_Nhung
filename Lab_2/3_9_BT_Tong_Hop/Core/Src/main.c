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
#include <stdio.h>
#include <string.h>
#include "SH1106.h"
#include "fonts.h"
#include "tm_stm32f4_mfrc522.h"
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
I2C_HandleTypeDef hi2c3;

SPI_HandleTypeDef hspi4;

TIM_HandleTypeDef htim6;

UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM6_Init(void);
static void MX_I2C3_Init(void);
static void MX_SPI4_Init(void);
static void MX_USART1_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#define DS1307_ADDR (0x68 << 1)
#define MAX_DEV 20
#define MAX_LOG 100

struct Time { uint8_t sec, min, hour, weekday, day, month, year; };
typedef struct { char id[11]; uint8_t borrowed; } Device;
typedef struct { struct Time t; char id[11]; uint8_t borrow; } Log;

Device dev[MAX_DEV];
Log logs[MAX_LOG];
int nDev = 0, nLog = 0, logPos = 0;
char lastID[11] = "";

uint8_t rxByte, rxLen = 0;
char cmd[20];
volatile uint8_t cmdReady = 0;

void Print(const char *s) { HAL_UART_Transmit(&huart1, (uint8_t *)s, strlen(s), 200); }
static uint8_t toBCD(uint8_t v)   { return ((v / 10) << 4) | (v % 10); }
static uint8_t fromBCD(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }

HAL_StatusTypeDef SetTime(const struct Time *t)
{
    uint8_t r[7] = { toBCD(t->sec), toBCD(t->min), toBCD(t->hour), toBCD(t->weekday),
                     toBCD(t->day), toBCD(t->month), toBCD(t->year) };
    return HAL_I2C_Mem_Write(&hi2c3, DS1307_ADDR, 0x00, I2C_MEMADD_SIZE_8BIT, r, 7, 100);
}

HAL_StatusTypeDef GetTime(struct Time *t)
{
    uint8_t r[7];
    HAL_StatusTypeDef st = HAL_I2C_Mem_Read(&hi2c3, DS1307_ADDR, 0x00,
                                            I2C_MEMADD_SIZE_8BIT, r, 7, 100);
    if (st != HAL_OK) return st;
    t->sec     = fromBCD(r[0] & 0x7F);
    t->min     = fromBCD(r[1]);
    t->hour    = fromBCD(r[2] & 0x3F);
    t->weekday = fromBCD(r[3]);
    t->day     = fromBCD(r[4]);
    t->month   = fromBCD(r[5]);
    t->year    = fromBCD(r[6]);
    return HAL_OK;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (!cmdReady) {
        if (rxByte == '\r' || rxByte == '\n') {
            if (rxLen > 0) { cmd[rxLen] = '\0'; rxLen = 0; cmdReady = 1; }
        } else if (rxLen < sizeof(cmd) - 1) {
            cmd[rxLen++] = rxByte;
        }
    }
    HAL_UART_Receive_IT(&huart1, &rxByte, 1);
}

int findDev(const char *id)
{
    for (int i = 0; i < nDev; i++)
        if (strcmp(dev[i].id, id) == 0) return i;
    return -1;
}

int countBorrowed(void)
{
    int n = 0;
    for (int i = 0; i < nDev; i++) n += dev[i].borrowed;
    return n;
}

void showText(int x, int y, char *s, FontDef_t *font)
{
    SH1106_GotoXY(x, y);
    SH1106_Puts(s, font, 1);
}

void showIdle(void)
{
    struct Time t;
    char s[24];
    SH1106_Fill(SH1106_COLOR_BLACK);
    if (GetTime(&t) == HAL_OK) {
        sprintf(s, "%02d:%02d:%02d", t.hour, t.min, t.sec);
        showText(20, 2, s, &Font_11x18);
        sprintf(s, "%02d/%02d/20%02d", t.day, t.month, t.year);
        showText(29, 26, s, &Font_7x10);
    } else {
        showText(20, 2, "RTC ERROR", &Font_11x18);
    }
    sprintf(s, "Borrowed: %02d/%02d", countBorrowed(), nDev);
    showText(12, 48, s, &Font_7x10);
    SH1106_UpdateScreen();
}

void showMessage(char *msg)
{
    SH1106_Fill(SH1106_COLOR_BLACK);
    showText(9, 10, msg, &Font_11x18);
    showText(9, 36, lastID, &Font_11x18);
    SH1106_UpdateScreen();
}

void handleCard(void)
{
    int i = findDev(lastID);
    if (i < 0) {
        showMessage("Unknown ID");
        Print("Unknown ID: "); Print(lastID); Print("\r\n");
        return;
    }

    dev[i].borrowed = !dev[i].borrowed;

    Log *l = &logs[logPos];
    memset(&l->t, 0, sizeof(l->t));
    GetTime(&l->t);
    strcpy(l->id, lastID);
    l->borrow = dev[i].borrowed;
    logPos = (logPos + 1) % MAX_LOG;
    if (nLog < MAX_LOG) nLog++;

    HAL_GPIO_WritePin(GPIOG, dev[i].borrowed ? GPIO_PIN_13 : GPIO_PIN_14, GPIO_PIN_SET);
    showMessage(dev[i].borrowed ? "Borrowed" : "Returned");
}

void handleCommand(void)
{
    char s[80];
    if (strcmp(cmd, "ADD") == 0) {
        if (lastID[0] == '\0')          Print("Scan a card first\r\n");
        else if (findDev(lastID) >= 0)  Print("Already registered\r\n");
        else if (nDev >= MAX_DEV)       Print("List full\r\n");
        else {
            strcpy(dev[nDev].id, lastID);
            dev[nDev].borrowed = 0;
            nDev++;
            Print("Added "); Print(lastID); Print("\r\n");
        }
    } else if (strcmp(cmd, "LIST") == 0) {
        for (int i = 0; i < nDev; i++) {
            sprintf(s, "%d. %s %s\r\n", i + 1, dev[i].id,
                    dev[i].borrowed ? "Borrowed" : "Available");
            Print(s);
        }
        sprintf(s, "Borrowed: %02d/%02d\r\n", countBorrowed(), nDev);
        Print(s);
    } else if (strcmp(cmd, "LOG") == 0) {
        for (int k = 0; k < nLog; k++) {
            Log *l = &logs[(logPos - nLog + k + MAX_LOG) % MAX_LOG];
            sprintf(s, "%02d/%02d/20%02d %02d:%02d:%02d %s %s\r\n",
                    l->t.day, l->t.month, l->t.year, l->t.hour, l->t.min, l->t.sec,
                    l->id, l->borrow ? "Borrow" : "Return");
            Print(s);
        }
        sprintf(s, "Records: %d\r\n", nLog);
        Print(s);
    } else {
        Print("Commands: ADD, LIST, LOG\r\n");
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
  MX_I2C3_Init();
  MX_SPI4_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  struct Time set = {0, 30, 14, 1, 27, 12, 26};
  SetTime(&set);

  HAL_Delay(200);
  SH1106_Init();
  TM_MFRC522_Init();
  HAL_UART_Receive_IT(&huart1, &rxByte, 1);
  Print("Ready. Commands: ADD, LIST, LOG\r\n");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	  static uint8_t present = 0, miss = 0;
	  uint8_t raw[MFRC522_MAX_LEN];

	  if (cmdReady) { handleCommand(); cmdReady = 0; }

	  if (TM_MFRC522_Check(raw) == MI_OK) {
	      char id[11];
	      sprintf(id, "%02X%02X%02X%02X%02X", raw[0], raw[1], raw[2], raw[3], raw[4]);
	      miss = 0;
	      if (!present || strcmp(id, lastID) != 0) {
	          present = 1;
	          strcpy(lastID, id);
	          handleCard();
	      }
	  } else if (present && ++miss >= 5) {
	      present = 0;
	      HAL_GPIO_WritePin(GPIOG, GPIO_PIN_13 | GPIO_PIN_14, GPIO_PIN_RESET);
	  }

	  if (!present) showIdle();
	  HAL_Delay(50);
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
  * @brief I2C3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C3_Init(void)
{

  /* USER CODE BEGIN I2C3_Init 0 */

  /* USER CODE END I2C3_Init 0 */

  /* USER CODE BEGIN I2C3_Init 1 */

  /* USER CODE END I2C3_Init 1 */
  hi2c3.Instance = I2C3;
  hi2c3.Init.ClockSpeed = 400000;
  hi2c3.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c3.Init.OwnAddress1 = 0;
  hi2c3.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c3.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c3.Init.OwnAddress2 = 0;
  hi2c3.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c3.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c3) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c3, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c3, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C3_Init 2 */

  /* USER CODE END I2C3_Init 2 */

}

/**
  * @brief SPI4 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI4_Init(void)
{

  /* USER CODE BEGIN SPI4_Init 0 */

  /* USER CODE END SPI4_Init 0 */

  /* USER CODE BEGIN SPI4_Init 1 */

  /* USER CODE END SPI4_Init 1 */
  /* SPI4 parameter configuration*/
  hspi4.Instance = SPI4;
  hspi4.Init.Mode = SPI_MODE_MASTER;
  hspi4.Init.Direction = SPI_DIRECTION_2LINES;
  hspi4.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi4.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi4.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi4.Init.NSS = SPI_NSS_SOFT;
  hspi4.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
  hspi4.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi4.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi4.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi4.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi4) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI4_Init 2 */

  /* USER CODE END SPI4_Init 2 */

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
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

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
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_4, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOG, GPIO_PIN_13|GPIO_PIN_14, GPIO_PIN_RESET);

  /*Configure GPIO pin : PE4 */
  GPIO_InitStruct.Pin = GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pin : PA0 */
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PG13 PG14 */
  GPIO_InitStruct.Pin = GPIO_PIN_13|GPIO_PIN_14;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI0_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI0_IRQn);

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
