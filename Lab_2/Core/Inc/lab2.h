#pragma once
#include "main.h"
#define LAB_STEP 9  // 6: RTC, 7: OLED, 8: RFID, 9: muon/tra
typedef struct { uint8_t sec,min,hour,weekday,day,month,year; } Time;
HAL_StatusTypeDef SetTime(const Time *t);
HAL_StatusTypeDef GetTime(Time *t);
void Lab2_Init(void);
void Lab2_Loop(void);
