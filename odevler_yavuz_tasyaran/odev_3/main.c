#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "inc/hw_ints.h"

#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/timer.h"
#include "driverlib/interrupt.h"

// LCD baglantilari
#define LCD_RS          GPIO_PIN_0
#define LCD_EN          GPIO_PIN_1

#define LCD_DATA_MASK   (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)

// Timer kesmesinde artacak saniye sayaci
volatile uint32_t elapsedSeconds = 0;

// Sistem saat frekansi
uint32_t systemClock;

// ------------------------------------------------
// GECIKME FONKSIYONU
// ------------------------------------------------

void DelayMs(uint32_t ms)
{
    SysCtlDelay((systemClock / 3000) * ms);
}

// ------------------------------------------------
// LCD 4 BIT VERI GONDERME
// ------------------------------------------------

void LCD_SendNibble(uint8_t data)
{
    GPIOPinWrite(GPIO_PORTB_BASE,
                 LCD_DATA_MASK,
                 (data & 0x0F) << 4);

    GPIOPinWrite(GPIO_PORTB_BASE, LCD_EN, LCD_EN);
    SysCtlDelay(100);

    GPIOPinWrite(GPIO_PORTB_BASE, LCD_EN, 0);
    SysCtlDelay(100);
}

// ------------------------------------------------
// LCD KOMUT GONDERME
// ------------------------------------------------

void LCD_Command(uint8_t command)
{
    GPIOPinWrite(GPIO_PORTB_BASE, LCD_RS, 0);

    LCD_SendNibble(command >> 4);
    LCD_SendNibble(command & 0x0F);

    DelayMs(2);
}

// ------------------------------------------------
// LCD KARAKTER GONDERME
// ------------------------------------------------

void LCD_Data(uint8_t data)
{
    GPIOPinWrite(GPIO_PORTB_BASE, LCD_RS, LCD_RS);

    LCD_SendNibble(data >> 4);
    LCD_SendNibble(data & 0x0F);

    DelayMs(1);
}

// ------------------------------------------------
// LCD BASLATMA
// ------------------------------------------------


void LCD_Init(void)
{
    DelayMs(50);

    GPIOPinWrite(GPIO_PORTB_BASE, LCD_RS, 0);
    GPIOPinWrite(GPIO_PORTB_BASE, LCD_EN, 0);

    LCD_SendNibble(0x03);
    SysCtlDelay(200000);

    LCD_SendNibble(0x03);
    SysCtlDelay(200000);

    LCD_SendNibble(0x03);
    SysCtlDelay(200000);

    LCD_SendNibble(0x02);
    SysCtlDelay(200000);

    LCD_Command(0x28);
    LCD_Command(0x0C);
    LCD_Command(0x06);
    LCD_Command(0x01);

    SysCtlDelay(200000);
}


// ------------------------------------------------
// LCD KONUM BELIRLEME
// ------------------------------------------------

void LCD_SetCursor(uint8_t row, uint8_t column)
{
    if (row == 0)
        LCD_Command(0x80 + column);
    else
        LCD_Command(0xC0 + column);
}

// ------------------------------------------------
// LCD YAZI YAZDIRMA
// ------------------------------------------------

void LCD_Print(const char *text)
{
    while (*text)
    {
        LCD_Data((uint8_t)*text);
        text++;
    }
}

// ------------------------------------------------
// TIMER 0A KESME FONKSIYONU
// ------------------------------------------------

void Timer0AIntHandler(void)
{
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT);

    elapsedSeconds++;
}

// ------------------------------------------------
// TIMER BASLATMA
// ------------------------------------------------

void Timer0_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_TIMER0))
    {
    }

    TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);

    // 1 saniyelik timer
    TimerLoadSet(TIMER0_BASE,
                 TIMER_A,
                 systemClock - 1);

    TimerIntRegister(TIMER0_BASE,
                     TIMER_A,
                     Timer0AIntHandler);

    IntEnable(INT_TIMER0A);

    TimerIntEnable(TIMER0_BASE,
                   TIMER_TIMA_TIMEOUT);

    TimerEnable(TIMER0_BASE, TIMER_A);
}

// ------------------------------------------------
// LCD PINLERINI AYARLAMA
// ------------------------------------------------

void LCD_GPIO_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB))
    {
    }

    GPIOPinTypeGPIOOutput(GPIO_PORTB_BASE,
                          LCD_RS |
                          LCD_EN |
                          LCD_DATA_MASK);
}

// ------------------------------------------------
// ANA PROGRAM
// ------------------------------------------------

int main(void)
{
    uint32_t lastDisplayed = 0;
    uint32_t currentSeconds;

    uint32_t hours;
    uint32_t minutes;
    uint32_t seconds;

    char timeText[17];

    // Sistem saatini 40 MHz yap
    SysCtlClockSet(SYSCTL_SYSDIV_5 |
                   SYSCTL_USE_PLL |
                   SYSCTL_XTAL_16MHZ |
                   SYSCTL_OSC_MAIN);

    systemClock = SysCtlClockGet();

    // LCD baslat
    LCD_GPIO_Init();
    LCD_Init();

    // LCD ilk yazilar
    LCD_SetCursor(0, 0);
    LCD_Print("Saat:");

    LCD_SetCursor(1, 0);
    LCD_Print("Timer Kesmesi");

    // Timer baslat
    Timer0_Init();

    // Genel kesmeleri aktif et
    IntMasterEnable();

    while (1)
    {
        // Timer kesmesinden gelen sayaci oku
        currentSeconds = elapsedSeconds;

        // Saniye degistiyse LCD'yi guncelle
        if (currentSeconds != lastDisplayed)
        {
            lastDisplayed = currentSeconds;

            // Saniyeyi saat, dakika ve saniyeye donustur
            hours = (currentSeconds / 3600) % 24;

            minutes = (currentSeconds / 60) % 60;

            seconds = currentSeconds % 60;

            // LCD icin saat metni olustur
            snprintf(timeText,
                     sizeof(timeText),
                     "%02lu:%02lu:%02lu",
                     (unsigned long)hours,
                     (unsigned long)minutes,
                     (unsigned long)seconds);

            // LCD ekranina yaz
            LCD_SetCursor(0, 6);
            LCD_Print(timeText);
        }
    }
}
