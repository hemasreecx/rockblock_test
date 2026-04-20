#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/uart.h"

#define UART_ID uart1
#define BAUD_RATE 19200
#define UART_TX_PIN 4
#define UART_RX_PIN 5

void rockblock_send(const char* cmd)
{
    uart_puts(UART_ID, cmd);
    uart_putc(UART_ID, '\r');   
}

int main()
{
    stdio_init_all();

    // Init UART for RockBLOCK
    uart_init(UART_ID, BAUD_RATE);
    gpio_set_function(UART_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART_RX_PIN, GPIO_FUNC_UART);

    sleep_ms(3000);  

    printf("RockBLOCK test starting...\n");

    while (true)
    {
        rockblock_send("AT");
        sleep_ms(300);

        while (uart_is_readable(UART_ID))
        {
            char c = uart_getc(UART_ID);
            printf("%c", c);  
        }

        printf("\n----\n");
        sleep_ms(3000);
    }
}