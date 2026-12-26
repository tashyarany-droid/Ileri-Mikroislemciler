#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

#include "inc/hw_memmap.h"
#include "inc/hw_ints.h"

#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/uart.h"
#include "driverlib/timer.h"
#include "driverlib/interrupt.h"
#include "driverlib/adc.h"
#include "driverlib/pin_map.h"

// LCD pinleri
#define LCD_RS   GPIO_PIN_0
#define LCD_E    GPIO_PIN_1
#define LCD_DATA (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)

// Saat
volatile uint32_t elapsedSeconds = 0;
volatile bool clockChanged = true;

// LCD ikinci satır (16 karakter)
char lcdText[17] = "Hazir           ";

// UART tamponu
char rxBuffer[32];
uint32_t rxIndex = 0;

void DelayMs(uint32_t ms)
{
    SysCtlDelay((SysCtlClockGet() / 3000) * ms);
}

void LCD_EnablePulse(void)
{
    GPIOPinWrite(GPIO_PORTB_BASE, LCD_E, LCD_E);
    SysCtlDelay(200);
    GPIOPinWrite(GPIO_PORTB_BASE, LCD_E, 0);
    SysCtlDelay(200);
}

void LCD_SendNibble(uint8_t data)
{
    GPIOPinWrite(GPIO_PORTB_BASE, LCD_DATA, (data & 0x0F) << 4);
    LCD_EnablePulse();
}

void LCD_Command(uint8_t command)
{
    GPIOPinWrite(GPIO_PORTB_BASE, LCD_RS, 0);
    LCD_SendNibble(command >> 4);
    LCD_SendNibble(command & 0x0F);
    DelayMs(2);
}

void LCD_Data(uint8_t data)
{
    GPIOPinWrite(GPIO_PORTB_BASE, LCD_RS, LCD_RS);
    LCD_SendNibble(data >> 4);
    LCD_SendNibble(data & 0x0F);
    DelayMs(1);
}

void LCD_Print(char *text)
{
    while (*text)
    {
        LCD_Data(*text++);
    }
}

void LCD_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB)) {}

    GPIOPinTypeGPIOOutput(GPIO_PORTB_BASE, LCD_RS | LCD_E | LCD_DATA);
    GPIOPinWrite(GPIO_PORTB_BASE, LCD_RS | LCD_E | LCD_DATA, 0);

    DelayMs(50);

    LCD_SendNibble(0x03);
    DelayMs(5);
    LCD_SendNibble(0x03);
    DelayMs(1);
    LCD_SendNibble(0x03);
    DelayMs(1);
    LCD_SendNibble(0x02);

    LCD_Command(0x28);
    LCD_Command(0x0C);
    LCD_Command(0x06);
    LCD_Command(0x01);

    DelayMs(5);
}

void UART0_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0);

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOA)) {}
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_UART0)) {}

    GPIOPinConfigure(GPIO_PA0_U0RX);
    GPIOPinConfigure(GPIO_PA1_U0TX);
    GPIOPinTypeUART(GPIO_PORTA_BASE, GPIO_PIN_0 | GPIO_PIN_1);

    UARTConfigSetExpClk(UART0_BASE,
                        SysCtlClockGet(),
                        9600,
                        UART_CONFIG_WLEN_8 |
                        UART_CONFIG_STOP_ONE |
                        UART_CONFIG_PAR_NONE);

    UARTEnable(UART0_BASE);
}

void UART_SendText(char *text)
{
    while (*text)
    {
        UARTCharPut(UART0_BASE, *text++);
    }
}

// ADC başlatma: PE3 / AIN0
void ADC_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0);

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOE)) {}
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_ADC0)) {}

    GPIOPinTypeADC(GPIO_PORTE_BASE, GPIO_PIN_3);

    ADCSequenceConfigure(ADC0_BASE, 3, ADC_TRIGGER_PROCESSOR, 0);
    ADCSequenceStepConfigure(ADC0_BASE, 3, 0,
                             ADC_CTL_CH0 | ADC_CTL_IE | ADC_CTL_END);

    ADCSequenceEnable(ADC0_BASE, 3);
    ADCIntClear(ADC0_BASE, 3);
}

uint32_t ADC_Read(void)
{
    uint32_t value;

    ADCProcessorTrigger(ADC0_BASE, 3);
    while (!ADCIntStatus(ADC0_BASE, 3, false)) {}
    ADCIntClear(ADC0_BASE, 3);
    ADCSequenceDataGet(ADC0_BASE, 3, &value);

    return value;
}

// Timer kesmesi (1 saniyede bir çalışır)
void Timer0AIntHandler(void)
{
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT);

    elapsedSeconds++;
    if (elapsedSeconds >= 86400)
    {
        elapsedSeconds = 0;
    }

    clockChanged = true;
}

void Timer0_Init(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_TIMER0)) {}

    TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);
    TimerLoadSet(TIMER0_BASE, TIMER_A, SysCtlClockGet() - 1);

    // Kesme fonksiyonunu vektör tablosuna bağla
    TimerIntRegister(TIMER0_BASE, TIMER_A, Timer0AIntHandler);

    TimerIntEnable(TIMER0_BASE, TIMER_TIMA_TIMEOUT);
    IntEnable(INT_TIMER0A);

    TimerEnable(TIMER0_BASE, TIMER_A);
}

void DisplaySecondLine(char *text)
{
    LCD_Command(0xC0);
    LCD_Print(text);
}

// LCD 1. satıra Saat + ADC yaz, 2. satıra metni yaz, ADC'yi C#'a gönder
void DisplayAllAndSendADC(void)
{
    uint32_t total;
    uint32_t hours, minutes, seconds;
    uint32_t adcValue;
    char line1[17];
    char uartText[24];

    IntMasterDisable();
    total = elapsedSeconds;
    IntMasterEnable();

    hours = total / 3600;
    minutes = (total % 3600) / 60;
    seconds = total % 60;

    adcValue = ADC_Read();

    // 16 karaktere tam sığacak şekilde Saat ve ADC formatı
    if (adcValue < 1000)
    {
        snprintf(line1, sizeof(line1), "%02lu:%02lu:%02lu ADC:%-3lu",
                 (unsigned long)hours, (unsigned long)minutes,
                 (unsigned long)seconds, (unsigned long)adcValue);
    }
    else
    {
        snprintf(line1, sizeof(line1), "%02lu:%02lu:%02luADC:%4lu",
                 (unsigned long)hours, (unsigned long)minutes,
                 (unsigned long)seconds, (unsigned long)adcValue);
    }

    LCD_Command(0x80);
    LCD_Print(line1);

    DisplaySecondLine(lcdText);

    // LCD'deki ADC değerini C# arayüzüne gönder
    sprintf(uartText, "ADC: %lu\n", (unsigned long)adcValue);
    UART_SendText(uartText);
}

void ProcessCommand(char *command)
{
    // C#'tan gelen ADC oku komutu
    if (command[0] == 'A')
    {
        DisplayAllAndSendADC();
    }
    // Saat gönderme (#HH:mm:ss)
    else if (command[0] == '#')
    {
        if (strlen(command) >= 9)
        {
            uint32_t h = (command[1] - '0') * 10 + (command[2] - '0');
            uint32_t m = (command[4] - '0') * 10 + (command[5] - '0');
            uint32_t s = (command[7] - '0') * 10 + (command[8] - '0');

            if (h < 24 && m < 60 && s < 60)
            {
                IntMasterDisable();
                elapsedSeconds = h * 3600 + m * 60 + s;
                IntMasterEnable();

                clockChanged = true;
            }
        }
    }
    // İsim veya metin gönderme (*metin)
    else if (command[0] == '*')
    {
        uint32_t i;
        for (i = 0; i < 16 && command[i + 1] != '\0'; i++)
        {
            lcdText[i] = command[i + 1];
        }
        while (i < 16)
        {
            lcdText[i++] = ' ';
        }
        lcdText[16] = '\0';

        DisplaySecondLine(lcdText);
    }
}

void UART_Process(void)
{
    while (UARTCharsAvail(UART0_BASE))
    {
        char received = UARTCharGetNonBlocking(UART0_BASE);

        if (received == '\n' || received == '\r')
        {
            if (rxIndex > 0)
            {
                rxBuffer[rxIndex] = '\0';
                ProcessCommand(rxBuffer);
                rxIndex = 0;
            }
        }
        else
        {
            if (rxIndex < sizeof(rxBuffer) - 1)
            {
                rxBuffer[rxIndex++] = received;
            }
            else
            {
                rxIndex = 0;
            }
        }
    }
}

int main(void)
{
    SysCtlClockSet(SYSCTL_SYSDIV_5 |
                   SYSCTL_USE_PLL |
                   SYSCTL_XTAL_16MHZ |
                   SYSCTL_OSC_MAIN);

    LCD_Init();
    UART0_Init();
    ADC_Init();
    Timer0_Init();

    IntMasterEnable();

    while (1)
    {
        UART_Process();

        if (clockChanged)
        {
            clockChanged = false;
            DisplayAllAndSendADC();
        }
    }
}
