#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "inc/hw_gpio.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"

#define KIRMIZI_LED GPIO_PIN_1                     // PF1
#define SW1         GPIO_PIN_4                     // PF4 (Surenin artmasi)
#define SW2         GPIO_PIN_0                     // PF0 (Surenin azalmasi - kilitli pin)

#define ADIM_MS     100
#define MIN_MS      100
#define MAX_MS      2000

volatile uint32_t sure_ms = 500;                   // Baslangic yanma/sonme suresi: 500 ms

// Milisaniye gecikme fonksiyonu (40 MHz)
void bekle_ms(uint32_t ms)
{
    if (ms == 0) return;
    SysCtlDelay((SysCtlClockGet() / 3000) * ms);
}

// Butonlari okur, ark (debounce) onler, sinirlari korur ve birakilmasini bekler
void Butonlari_Kontrol_Et(void)
{
    // SW1 kontrolu (pull-up aktif oldugu icin basilinca 0 okunur)
    if ((GPIOPinRead(GPIO_PORTF_BASE, SW1) & SW1) == 0)
    {
        bekle_ms(20);                              // Ark (bounce) onleme gecikmesi
        if ((GPIOPinRead(GPIO_PORTF_BASE, SW1) & SW1) == 0)
        {
            if (sure_ms + ADIM_MS <= MAX_MS)
            {
                sure_ms += ADIM_MS;                // Sureyi 100 ms artir (max 2000 ms)
            }
            // Basili tutuldugunda tekrar saymamasi icin birakilana kadar bekle
            while ((GPIOPinRead(GPIO_PORTF_BASE, SW1) & SW1) == 0) {}
            bekle_ms(20);                          // Birakma arki icin gecikme
        }
    }

    // SW2 kontrolu
    if ((GPIOPinRead(GPIO_PORTF_BASE, SW2) & SW2) == 0)
    {
        bekle_ms(20);                              // Ark (bounce) onleme gecikmesi
        if ((GPIOPinRead(GPIO_PORTF_BASE, SW2) & SW2) == 0)
        {
            if (sure_ms >= MIN_MS + ADIM_MS)
            {
                sure_ms -= ADIM_MS;                // Sureyi 100 ms azalt (min 100 ms)
            }
            // Buton birakilana kadar bekle
            while ((GPIOPinRead(GPIO_PORTF_BASE, SW2) & SW2) == 0) {}
            bekle_ms(20);                          // Birakma arki icin gecikme
        }
    }
}

// Bekleme suresini 10 ms'lik parcalara bolerek her adimda butonlari dinler
void Bekle_ve_Dinle(uint32_t ms)
{
    uint32_t gecen = 0;

    while (gecen < ms)
    {
        Butonlari_Kontrol_Et();
        bekle_ms(10);
        gecen += 10;

        // Bekleme sirasinda sure azaltildiysa yeni sureye hizlica uyum sagla
        if (gecen >= sure_ms)
        {
            break;
        }
    }
}

int main(void)
{
    // Sistem saatini 40 MHz olarak ayarla
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_XTAL_16MHZ | SYSCTL_OSC_MAIN);

    // Port F cevresel birimini aktif et
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOF)) {}

    // PF0 (SW2) NMI pini oldugu icin once kilidini ac
    HWREG(GPIO_PORTF_BASE + GPIO_O_LOCK) = GPIO_LOCK_KEY;
    HWREG(GPIO_PORTF_BASE + GPIO_O_CR) |= SW2;
    HWREG(GPIO_PORTF_BASE + GPIO_O_LOCK) = 0;

    // PF1 cikis (LED), PF0 ve PF4 dahili pull-up direncli giris (Butonlar)
    GPIOPinTypeGPIOOutput(GPIO_PORTF_BASE, KIRMIZI_LED);
    GPIOPinTypeGPIOInput(GPIO_PORTF_BASE, SW1 | SW2);
    GPIOPadConfigSet(GPIO_PORTF_BASE, SW1 | SW2, GPIO_STRENGTH_2MA, GPIO_PIN_TYPE_STD_WPU);

    while (1)
    {
        GPIOPinWrite(GPIO_PORTF_BASE, KIRMIZI_LED, KIRMIZI_LED); // LED yak
        Bekle_ve_Dinle(sure_ms);

        GPIOPinWrite(GPIO_PORTF_BASE, KIRMIZI_LED, 0);           // LED sondur
        Bekle_ve_Dinle(sure_ms);
    }
}
