/*
 * lcd.h - Simple driver for LCD 16x02 modules
 *
 *  Created on: 21 Nov 2026
 *      Author: DCT
 */

#ifndef INC_LCD_H_
#define INC_LCD_H_

#include "stm32f4xx_hal.h"

/* Module pin definition */
/* Function definition */

void LCD_Send_Command (unsigned char x); 
void LCD_Write_One_Char(unsigned char c);
void LCD_Write_String(char const *s);
void LCD_init();

#endif /* INC_LCD_H_ */
