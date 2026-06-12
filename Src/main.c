#include <stdint.h>
#include <stdio.h>

/* =========================================================
   RCC
========================================================= */
#define RCC_BASE        0x40023800UL
#define RCC_AHB1ENR     (*(volatile uint32_t*)(RCC_BASE + 0x30))

/* =========================================================
   GPIOB
========================================================= */
#define GPIOB_BASE      0x40020400UL
#define GPIOB_MODER     (*(volatile uint32_t*)(GPIOB_BASE + 0x00))
#define GPIOB_IDR       (*(volatile uint32_t*)(GPIOB_BASE + 0x10))
#define GPIOB_ODR       (*(volatile uint32_t*)(GPIOB_BASE + 0x14))

/* =========================================================
   DHT PIN
========================================================= */
#define DHT_PIN 0

/* =========================================================
   SWV (ITM)
========================================================= */
#define DEMCR           (*(volatile uint32_t*)0xE000EDFC)
#define ITM_TCR         (*(volatile uint32_t*)0xE0000E80)
#define ITM_TER         (*(volatile uint32_t*)0xE0000E00)
#define ITM_STIM0       (*(volatile uint32_t*)0xE0000000)

/* =========================================================
   SIMPLE DELAY (for 16 MHz HSI)
========================================================= */
void delay_us(volatile uint32_t us)
{
    while(us--)
    {
        volatile uint32_t i = 16;
        while(i--);
    }
}

void delay_ms(uint32_t ms)
{
    while(ms--)
        delay_us(1000);
}

/* =========================================================
   GPIO CONTROL
========================================================= */
void gpio_output(void)
{
    GPIOB_MODER &= ~(3U << (DHT_PIN * 2));
    GPIOB_MODER |=  (1U << (DHT_PIN * 2));
}

void gpio_input(void)
{
    GPIOB_MODER &= ~(3U << (DHT_PIN * 2));
}

void dht_low(void)
{
    GPIOB_ODR &= ~(1U << DHT_PIN);
}

void dht_high(void)
{
    GPIOB_ODR |= (1U << DHT_PIN);
}

uint8_t dht_read_pin(void)
{
    return (GPIOB_IDR & (1U << DHT_PIN)) ? 1 : 0;
}

/* =========================================================
   CLOCK ENABLE
========================================================= */
void clock_init(void)
{
    RCC_AHB1ENR |= (1 << 1);   // GPIOB clock enable
}

/* =========================================================
   SWV INIT
========================================================= */
void SWV_Init(void)
{
    DEMCR |= (1 << 24);        // enable trace
    ITM_TCR = 0x0001000D;
    ITM_TER = 0x1;
}

int fputc(int ch, FILE *f)
{
    while(!(ITM_TCR & 1));
    ITM_STIM0 = ch;
    return ch;
}

/* =========================================================
   DHT11 PROTOCOL
========================================================= */
void dht_start(void)
{
    gpio_output();

    dht_low();
    delay_ms(20);

    dht_high();
    delay_us(30);

    gpio_input();
}

uint8_t dht_response(void)
{
    uint32_t timeout = 0;

    while(dht_read_pin())
        if(++timeout > 10000) return 0;

    timeout = 0;
    while(!dht_read_pin())
        if(++timeout > 10000) return 0;

    timeout = 0;
    while(dht_read_pin())
        if(++timeout > 10000) return 0;

    return 1;
}

uint8_t dht_read_byte(void)
{
    uint8_t i, data = 0;

    for(i = 0; i < 8; i++)
    {
        while(!dht_read_pin());

        delay_us(40);

        if(dht_read_pin())
            data |= (1 << (7 - i));

        while(dht_read_pin());
    }

    return data;
}

uint8_t dht_read(uint8_t *temp, uint8_t *hum)
{
    uint8_t h1, h2, t1, t2, sum;

    dht_start();

    if(!dht_response())
        return 0;

    h1 = dht_read_byte();
    h2 = dht_read_byte();
    t1 = dht_read_byte();
    t2 = dht_read_byte();
    sum = dht_read_byte();

    if(sum != (h1 + h2 + t1 + t2))
        return 0;

    *hum = h1;
    *temp = t1;

    return 1;
}

/* =========================================================
   MAIN
========================================================= */
int main(void)
{
    uint8_t temp, hum;

    clock_init();
    SWV_Init();

    printf("DHT11 SWV Started\r\n");

    while(1)
    {
        if(dht_read(&temp, &hum))
        {
            printf("Temp = %d C | Hum = %d %%\r\n",
                   temp, hum);
        }
        else
        {
            printf("Sensor Error\r\n");
        }

        delay_ms(2000);
    }
}
