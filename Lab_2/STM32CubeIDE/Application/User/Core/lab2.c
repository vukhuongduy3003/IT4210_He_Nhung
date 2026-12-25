#include "lab2.h"
#include "SH1106.h"
#include "tm_stm32f4_mfrc522.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
extern I2C_HandleTypeDef hi2c3;
extern UART_HandleTypeDef huart1;
#define RTC_ADDR (0x68U << 1)
#define MAX_DEV 20
#define MAX_LOG 100

// 3.6: DS1307 luu BCD. Vi du 45 giay luu thanh 0x45.
static uint8_t bcd(unsigned x) { return (x/10)*16+x%10; }
static uint8_t dec(uint8_t x) {
    return ((x&15)>9 || (x>>4)>9) ? 255 : (x>>4)*10+(x&15);
}
static int valid(const Time *t) {
    static const int days[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
    return t && t->year<=99 && t->month>=1 && t->month<=12 &&
        t->day>=1 && t->day<=days[t->month]+(t->month==2 && t->year%4==0) &&
        t->weekday>=1 && t->weekday<=7 && t->hour<24 && t->min<60 && t->sec<60;
}
HAL_StatusTypeDef SetTime(const Time *t) {
    if(!valid(t)) return HAL_ERROR;
    uint8_t r[]={bcd(t->sec),bcd(t->min),bcd(t->hour),t->weekday,
                 bcd(t->day),bcd(t->month),bcd(t->year)};
    return HAL_I2C_Mem_Write(&hi2c3,RTC_ADDR,0,I2C_MEMADD_SIZE_8BIT,r,7,100);
}
HAL_StatusTypeDef GetTime(Time *t) {
    uint8_t r[7];
    if(!t || HAL_I2C_Mem_Read(&hi2c3,RTC_ADDR,0,I2C_MEMADD_SIZE_8BIT,r,7,100)!=HAL_OK)
        return HAL_ERROR;
    if((r[0]&0x80) || (r[2]&0x40)) return HAL_ERROR; // CH=1 hoac che do 12h
    *t=(Time){dec(r[0]),dec(r[1]),dec(r[2]),r[3],dec(r[4]),dec(r[5]),dec(r[6])};
    return valid(t)?HAL_OK:HAL_ERROR;
}
static void sendText(const char *fmt,...) {
    char out[96];
    va_list ap;
    va_start(ap,fmt);
    vsnprintf(out,sizeof out,fmt,ap);
    va_end(ap);
    HAL_UART_Transmit(&huart1,(uint8_t*)out,strlen(out),200);
}

// 3.7: chi cap nhat man hinh khi noi dung thay doi.
static int oled;
static void screen(char *a,char *b,char *c) {
    if(!oled) return;
    SH1106_Fill(SH1106_COLOR_BLACK);
    SH1106_GotoXY(3,1);  SH1106_Puts(a,&Font_11x18,SH1106_COLOR_WHITE);
    SH1106_GotoXY(3,23); SH1106_Puts(b,&Font_7x10,SH1106_COLOR_WHITE);
    SH1106_GotoXY(3,44); SH1106_Puts(c,&Font_7x10,SH1106_COLOR_WHITE);
    SH1106_UpdateScreen();
}

// 3.9: moi ID gom 4 byte UID va 1 byte BCC nhu thu vien mau.
typedef struct { char id[11]; int borrowed; } Device;
typedef struct { Time t; int index,borrow; } Record;
static Device devices[MAX_DEV];
static Record logs[MAX_LOG];
static int total,borrowed,nextLog,nLog,held,misses;
static char last[11];
static uint32_t lastClock,lastPoll;
static int findID(const char *id) {
    for(int i=0;i<total;i++) if(!strcmp(devices[i].id,id)) return i;
    return -1;
}
static void idle(void) {
    Time t;
    char date[20],clock[20],count[24]="";
    if(LAB_STEP==9) snprintf(count,sizeof count,"Borrowed: %02d/%02d",borrowed,total);
    if(GetTime(&t)!=HAL_OK) {
        sendText("RTC ERROR: check I2C or SET DDMMYYhhmmssW\r\n");
        screen("RTC ERROR","Check I2C / SET",count);
        return;
    }
    snprintf(date,sizeof date,"%02d/%02d/20%02d",t.day,t.month,t.year);
    snprintf(clock,sizeof clock,"%02d:%02d:%02d",t.hour,t.min,t.sec);
    if(LAB_STEP<9) sendText("%s %s\r\n",date,clock);
    screen(clock,date,count);
}
static void onCard(void) {
    sendText("ID %s\r\n",last);
    if(LAB_STEP==8) { screen("RFID",last,""); return; }
    int i=findID(last);
    if(i<0) { screen("Unknown ID",last,""); sendText("Unknown ID\r\n"); return; }
    Time t;
    if(GetTime(&t)!=HAL_OK) {
        screen("RTC ERROR",last,"No change");
        sendText("RTC ERROR: no change\r\n");
        return;
    }
    int take=!devices[i].borrowed;
    devices[i].borrowed=take;
    borrowed+=take?1:-1;
    logs[nextLog]=(Record){t,i,take};
    nextLog=(nextLog+1)%MAX_LOG;
    if(nLog<MAX_LOG) nLog++;
    HAL_GPIO_WritePin(GPIOG,take?GPIO_PIN_13:GPIO_PIN_14,GPIO_PIN_SET);
    char *msg=take?"Borrowed":"Returned";
    screen(msg,last,"");
    sendText("%s\r\n",msg);
}

// 3.8: khoi dong lai truong RF moi lan do de the dang giu tra loi lai.
static void pollCard(void) {
    uint8_t raw[MFRC522_MAX_LEN]={0};
    TM_MFRC522_AntennaOff();
    HAL_Delay(6);
    TM_MFRC522_AntennaOn();
    HAL_Delay(8);
    if(TM_MFRC522_Request(PICC_REQALL,raw)==MI_OK &&
       TM_MFRC522_Anticoll(raw)==MI_OK) {
        misses=0;
        if(held) return;
        held=1;
        for(int i=0;i<5;i++) snprintf(last+2*i,3,"%02X",raw[i]);
        onCard();
    } else if(held && ++misses>=4) {
        held=0;
        HAL_GPIO_WritePin(GPIOG,GPIO_PIN_13|GPIO_PIN_14,GPIO_PIN_RESET);
        lastClock=HAL_GetTick()-1000U;
    }
}

// USART1: ngat nhan tung byte, vong lap chinh xu ly sau CR hoac LF.
static uint8_t rx;
static char cmd[40];
static volatile int ready;
static unsigned pos;
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *h) {
    if(h!=&huart1) return;
    if(!ready) {
        if(rx=='\r'||rx=='\n') {
            if(pos) {
                if(pos>=sizeof cmd) pos=0;
                cmd[pos]=0;
                pos=0;
                ready=1;
            }
        } else if(pos<sizeof cmd) cmd[pos++]=rx;
    }
    HAL_UART_Receive_IT(h,&rx,1);
}
static int pair(const char *p) { return (p[0]-'0')*10+p[1]-'0'; }
static void command(void) {
    if(!strncmp(cmd,"SET ",4) && strlen(cmd)==17 &&
       strspn(cmd+4,"0123456789")==13) {
        char *p=cmd+4;
        Time t={pair(p+10),pair(p+8),pair(p+6),p[12]-'0',pair(p),pair(p+2),pair(p+4)};
        sendText(SetTime(&t)==HAL_OK?"SET OK\r\n":"SET ERROR\r\n");
    } else if(LAB_STEP==9 && !strcmp(cmd,"ADD")) {
        if(!last[0]) sendText("Scan first\r\n");
        else if(findID(last)>=0) sendText("Already registered\r\n");
        else if(total>=MAX_DEV) sendText("Full\r\n");
        else {
            strcpy(devices[total++].id,last);
            sendText("Added %s\r\n",last);
        }
    } else if(LAB_STEP==9 && !strcmp(cmd,"LIST")) {
        sendText("Borrowed: %02d/%02d\r\n",borrowed,total);
        for(int i=0;i<total;i++) sendText("%s %s\r\n",devices[i].id,
            devices[i].borrowed?"Borrowed":"Available");
    } else if(LAB_STEP==9 && !strcmp(cmd,"LOG")) {
        sendText("Records: %d\r\n",nLog);
        for(int i=0;i<nLog;i++) {
            Record r=logs[(nextLog+MAX_LOG-nLog+i)%MAX_LOG];
            Time t=r.t;
            sendText("%02d/%02d/20%02d %02d:%02d:%02d %s %s\r\n",
                t.day,t.month,t.year,t.hour,t.min,t.sec,devices[r.index].id,
                r.borrow?"Borrow":"Return");
        }
    } else sendText("SET DDMMYYhhmmssW | Step 9: ADD LIST LOG\r\n");
}
void Lab2_Init(void) {
    HAL_GPIO_WritePin(GPIOE,GPIO_PIN_4,GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOG,GPIO_PIN_13|GPIO_PIN_14,GPIO_PIN_RESET);
    HAL_UART_Receive_IT(&huart1,&rx,1);
    sendText("Lab 2 - 3.%d\r\n",LAB_STEP);
    if(LAB_STEP>=7) {
        oled=SH1106_Init();
        sendText(oled?"OLED OK\r\n":"OLED ERROR\r\n");
    }
    if(LAB_STEP>=8) {
        TM_MFRC522_Init();
        sendText("RC522 version: %02X\r\n",TM_MFRC522_ReadRegister(0x37));
    }
    lastClock=HAL_GetTick()-1000U;
}
void Lab2_Loop(void) {
    if(ready) { command(); ready=0; }
    if(LAB_STEP>=8 && HAL_GetTick()-lastPoll>=80U) {
        lastPoll=HAL_GetTick();
        pollCard();
    }
    if(!held && HAL_GetTick()-lastClock>=1000U) {
        lastClock=HAL_GetTick();
        idle();
    }
}
