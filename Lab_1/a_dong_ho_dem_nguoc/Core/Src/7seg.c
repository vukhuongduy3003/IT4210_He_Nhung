/*
 * 7seg.cpp
 *
 *  Created on: Mar 20, 2025
 *      Author: TrungNL
 */

#include "main.h"
#include "7seg.h"

static int DisplayValue = 0;
static int pos = 0;

static const unsigned char Mask[] = {
    0x3F, // 0
    0x06, // 1
    0x5B, // 2
    0x4F, // 3
    0x66, // 4
    0x6D, // 5
    0x7D, // 6
    0x07, // 7
    0x7F, // 8
    0x6F  // 9
};

void Set7SegDisplayValue(int val)
{
    DisplayValue = val;
}

void Run7SegDisplay(void)
{
    unsigned char val;

    // Tat ca 4 LED truoc khi doi du lieu
    HAL_GPIO_WritePin(GPIOG,
        GPIO_PIN_2 | GPIO_PIN_3 |
        GPIO_PIN_4 | GPIO_PIN_5,
        GPIO_PIN_RESET);

    // Chon chu so can hien thi
    if (pos == 0)
    {
        val = Mask[DisplayValue % 10];
    }
    else if (pos == 1)
    {
        val = Mask[(DisplayValue / 10) % 10];
    }
    else if (pos == 2)
    {
        val = Mask[(DisplayValue / 100) % 10];

        // Bat dau cham giua phut va giay
        val = val | 0x80;
    }
    else
    {
        val = Mask[(DisplayValue / 1000) % 10];
    }

    // Dieu khien cac thanh LED
    if (val & 0x01)
        HAL_GPIO_WritePin(PORT_7SEG_A,
            PIN_7SEG_A, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(PORT_7SEG_A,
            PIN_7SEG_A, GPIO_PIN_RESET);

    if (val & 0x02)
        HAL_GPIO_WritePin(PORT_7SEG_B,
            PIN_7SEG_B, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(PORT_7SEG_B,
            PIN_7SEG_B, GPIO_PIN_RESET);

    if (val & 0x04)
        HAL_GPIO_WritePin(PORT_7SEG_C,
            PIN_7SEG_C, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(PORT_7SEG_C,
            PIN_7SEG_C, GPIO_PIN_RESET);

    if (val & 0x08)
        HAL_GPIO_WritePin(PORT_7SEG_D,
            PIN_7SEG_D, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(PORT_7SEG_D,
            PIN_7SEG_D, GPIO_PIN_RESET);

    if (val & 0x10)
        HAL_GPIO_WritePin(PORT_7SEG_E,
            PIN_7SEG_E, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(PORT_7SEG_E,
            PIN_7SEG_E, GPIO_PIN_RESET);

    if (val & 0x20)
        HAL_GPIO_WritePin(PORT_7SEG_F,
            PIN_7SEG_F, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(PORT_7SEG_F,
            PIN_7SEG_F, GPIO_PIN_RESET);

    if (val & 0x40)
        HAL_GPIO_WritePin(PORT_7SEG_G,
            PIN_7SEG_G, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(PORT_7SEG_G,
            PIN_7SEG_G, GPIO_PIN_RESET);

    if (val & 0x80)
        HAL_GPIO_WritePin(PORT_7SEG_P,
            PIN_7SEG_P, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(PORT_7SEG_P,
            PIN_7SEG_P, GPIO_PIN_RESET);

    // Bat LED tuong ung
    if (pos == 0)
    {
        HAL_GPIO_WritePin(GPIOG,
            GPIO_PIN_2, GPIO_PIN_SET);
    }
    else if (pos == 1)
    {
        HAL_GPIO_WritePin(GPIOG,
            GPIO_PIN_3, GPIO_PIN_SET);
    }
    else if (pos == 2)
    {
        HAL_GPIO_WritePin(GPIOG,
            GPIO_PIN_4, GPIO_PIN_SET);
    }
    else
    {
        HAL_GPIO_WritePin(GPIOG,
            GPIO_PIN_5, GPIO_PIN_SET);
    }

    pos++;

    if (pos >= 4)
    {
        pos = 0;
    }
}

