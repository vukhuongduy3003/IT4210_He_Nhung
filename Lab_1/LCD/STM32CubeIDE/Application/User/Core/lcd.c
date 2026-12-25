/*
 * lcd.cpp
 *
 *  Created on: 21 Nov 2026
 *      Author: DCT
 */
#include "main.h"
#include "lcd.h"
#include "stm32f4xx_hal.h"
#include <string.h>

void LCD_Send_Command (unsigned char x) {
	//unsigned char LCD_DATA = x;
	GPIOD->ODR = (x << 8);	//LCD_DATA
	HAL_GPIO_WritePin(GPIOG, GPIO_PIN_3, GPIO_PIN_RESET); 	//RS = 0
	HAL_GPIO_WritePin(GPIOG, GPIO_PIN_2, GPIO_PIN_RESET); 	//RW = 0
	HAL_GPIO_WritePin(GPIOG, GPIO_PIN_4, GPIO_PIN_SET); 	//EN = 1
	HAL_Delay(1);
	HAL_GPIO_WritePin(GPIOG, GPIO_PIN_4, GPIO_PIN_RESET); 	//EN = 0
	HAL_Delay(1);
	HAL_GPIO_WritePin(GPIOG, GPIO_PIN_4, GPIO_PIN_SET); 	//EN = 1
}

void LCD_Write_One_Char(unsigned char c) {
	GPIOD->ODR = (c << 8);	//LCD_DATA
	HAL_GPIO_WritePin(GPIOG, GPIO_PIN_3, GPIO_PIN_SET); 	//RS = 1
	HAL_GPIO_WritePin(GPIOG, GPIO_PIN_2, GPIO_PIN_RESET); 	//RW = 0
	HAL_GPIO_WritePin(GPIOG, GPIO_PIN_4, GPIO_PIN_SET); 	//EN = 1
	HAL_Delay(1);
	HAL_GPIO_WritePin(GPIOG, GPIO_PIN_4, GPIO_PIN_RESET); 	//EN = 0
	HAL_Delay(1);
	HAL_GPIO_WritePin(GPIOG, GPIO_PIN_4, GPIO_PIN_SET); 	//EN = 1
}

void LCD_Write_String(char const *s) {
	unsigned char length;
	length=strlen(s); 		//Get string's length
	while(length!=0)
	{
		LCD_Write_One_Char(*s); //Write string s to LCD
		s++; //Shift the cursor next
		length--;
	}
}

void LCD_init()
{
	//Chon che do 5x7 pixel, 2 lines	
	LCD_Send_Command(0x38); 			
	//Bat hien thi, nhap nhay con tro	
	LCD_Send_Command(0x0E); 	LCD_Send_Command(0x01); //Xoa man hinh	
	LCD_Send_Command(0x80); //Ve dau dong	
}


