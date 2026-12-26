#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"

// LCD Pin Tanimlamalari (PB0: RS, PB1: E, PB4-PB7: D4-D7, RW: GND)
#define LCD_PORT    GPIO_PORTB_BASE
#define LCD_RS      GPIO_PIN_0
#define LCD_E       GPIO_PIN_1
#define LCD_DATA    (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)

// Milisaniye cinsinden gecikme fonksiyonu (40 MHz saat frekansina gore)
void bekle_ms(uint32_t ms)
{
    if (ms == 0) return;
    SysCtlDelay((SysCtlClockGet() / 3000) * ms);
}

// Mikrosaniye cinsinden kisa gecikme (E darbesi ve komut suresi icin)
void bekle_us(uint32_t us)
{
    if (us == 0) return;
    SysCtlDelay((SysCtlClockGet() / 3000000) * us);
}

// Ust 4 biti PB4-PB7 pinlerine yazar ve E pinine 1-0 darbesi verir
void LCD_Yarim(uint8_t veri)
{
    GPIOPinWrite(LCD_PORT, LCD_DATA, veri & 0xF0); // Ust 4 bit maskeleme
    GPIOPinWrite(LCD_PORT, LCD_E, LCD_E);          // E = 1
    bekle_us(50);
    GPIOPinWrite(LCD_PORT, LCD_E, 0);              // E = 0 (dusen kenarda veri alinir)
    bekle_us(50);
}

// RS = 0 ile LCD'ye 8-bit komutu 4-bitlik iki parca halinde gonderir
void LCD_Komut(uint8_t komut)
{
    GPIOPinWrite(LCD_PORT, LCD_RS, 0);             // RS = 0 (Komut modu)
    LCD_Yarim(komut & 0xF0);                       // Once ust 4 bit
    LCD_Yarim((komut << 4) & 0xF0);                // Sonra alt 4 bit

    if (komut == 0x01 || komut == 0x02)
        bekle_ms(2);                               // Temizle ve basa don komutlari uzun surer
    else
        bekle_us(50);
}

// RS = 1 ile LCD'ye tek bir ASCII karakter gonderir
void LCD_Karakter(char c)
{
    GPIOPinWrite(LCD_PORT, LCD_RS, LCD_RS);        // RS = 1 (Veri modu)
    LCD_Yarim((uint8_t)c & 0xF0);                  // Once ust 4 bit
    LCD_Yarim(((uint8_t)c << 4) & 0xF0);           // Sonra alt 4 bit
    bekle_us(50);
}

// Ekrani temizler ve imleci basa alir
void LCD_Temizle(void)
{
    LCD_Komut(0x01);
    bekle_ms(2);
}

// Imleci istenen satir (1 veya 2) ve sutuna (0-15) tasir
void LCD_Git(uint8_t satir, uint8_t sutun)
{
    if (satir == 1)
        LCD_Komut(0x80 + sutun);
    else
        LCD_Komut(0xC0 + sutun);
}

// Verilen metni karakter karakter LCD'ye yazar
void LCD_Yazi(const char *s)
{
    while (*s != '\0')
    {
        LCD_Karakter(*s);
        s++;
    }
}

// HD44780 4-bit baslatma sirasi
void LCD_Baslat(void)
{
    bekle_ms(20);                                  // Enerji sonrasi en az 15 ms bekle
    GPIOPinWrite(LCD_PORT, LCD_RS, 0);             // RS = 0

    // 3 kez 0x30 (yalnizca ust 4 bit) ile senkronizasyon
    LCD_Yarim(0x30); bekle_ms(5);
    LCD_Yarim(0x30); bekle_ms(5);
    LCD_Yarim(0x30); bekle_ms(5);

    // 4-bit moda gecis
    LCD_Yarim(0x20); bekle_ms(5);

    LCD_Komut(0x28);                               // 4-bit, 2 satir, 5x8 nokta
    LCD_Komut(0x0C);                               // Ekran acik, imlec kapali
    LCD_Komut(0x06);                               // Yazim yonunu saga ayarla
    LCD_Temizle();                                 // Ekrani temizle (0x01)
}

int main(void)
{
    uint8_t i;

    // Sistem saatini 40 MHz olarak ayarla
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_XTAL_16MHZ | SYSCTL_OSC_MAIN);

    // Port B cevresel birimini aktif et
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB)) {}

    // LCD pinlerini cikis yap
    GPIOPinTypeGPIOOutput(LCD_PORT, LCD_RS | LCD_E | LCD_DATA);

    LCD_Baslat();

    // Imleci acip kapatma komutlari gosterimi
    LCD_Komut(0x0E);                               // Ekran acik, imlec acik
    LCD_Git(1, 4);
    LCD_Yazi("AD SOYAD");                          // Kendi adini yaz (Turkce harfsiz)
    LCD_Git(2, 3);
    LCD_Yazi("1234567890");                        // Kendi ogrenci numarani yaz
    bekle_ms(1000);
    LCD_Komut(0x0C);                               // Ekran acik, imlec kapali

    // Kalan sureyle birlikte toplam 3 saniye ekranda tut
    bekle_ms(2000);
    LCD_Temizle();

    while (1)
    {
        LCD_Temizle();                             // Ekrani ve kaydirma ofsetini sifirla
        LCD_Git(2, 16);                            // 2. satirin gorunmeyen sag kismina yaz
        LCD_Yazi("MIKROISLEMCI");

        // Yaziyi sagdan sola kaydir (0x18: ekrani sola kaydir)
        for (i = 0; i < 20; i++)
        {
            LCD_Komut(0x18);
            bekle_ms(250);
        }

        // Ekrani saga kaydirma komutu kullanimi (0x1C: ekrani saga kaydir)
        for (i = 0; i < 4; i++)
        {
            LCD_Komut(0x1C);
            bekle_ms(250);
        }

        // Yazinin tamamen soldan cikmasi icin sola kaydirmaya devam et
        for (i = 0; i < 12; i++)
        {
            LCD_Komut(0x18);
            bekle_ms(250);
        }
    }
}
