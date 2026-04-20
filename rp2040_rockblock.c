#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "pico/time.h"

// ─── Configuration ────────────────────────────────────────────────────────────

#define UART_ID         uart1
#define BAUD_RATE       19200
#define UART_TX_PIN     5
#define UART_RX_PIN     4

#define RESPONSE_BUF_SIZE   256
#define BYTE_TIMEOUT_MS     500     // wait this long after last byte before giving up
#define CMD_TIMEOUT_MS      5000    // max total time to wait for a response

// ─── rockblock_read ───────────────────────────────────────────────────────────
//
// Reads UART response into buf until:
//   - BYTE_TIMEOUT_MS of silence (normal end of response), OR
//   - CMD_TIMEOUT_MS total elapsed (safety ceiling), OR
//   - buffer full
//
// Returns number of bytes read.

static uint16_t rockblock_read(char* buf, uint16_t buf_size)
{
    uint16_t idx     = 0;
    uint32_t start   = to_ms_since_boot(get_absolute_time());
    uint32_t last_rx = start;

    memset(buf, 0, buf_size);

    while (idx < buf_size - 1)
    {
        uint32_t now = to_ms_since_boot(get_absolute_time());

        // Safety ceiling — never wait more than CMD_TIMEOUT_MS total
        if ((now - start) >= CMD_TIMEOUT_MS)
            break;

        // Silence timeout — stop if no byte received for BYTE_TIMEOUT_MS
        if (idx > 0 && (now - last_rx) >= BYTE_TIMEOUT_MS)
            break;

        if (uart_is_readable(UART_ID))
        {
            buf[idx++] = uart_getc(UART_ID);
            last_rx = to_ms_since_boot(get_absolute_time());
        }
    }

    buf[idx] = '\0';
    return idx;
}

// ─── rockblock_send ───────────────────────────────────────────────────────────

static void rockblock_send(const char* cmd)
{
    uart_puts(UART_ID, cmd);
    uart_putc(UART_ID, '\r');
}

// ─── rockblock_cmd ────────────────────────────────────────────────────────────
//
// Sends a command, reads the response into buf, and prints both.
// Returns true if "OK" appears anywhere in the response.

static bool rockblock_cmd(const char* cmd, char* buf, uint16_t buf_size)
{
    printf(">> %s\n", cmd);

    rockblock_send(cmd);
    uint16_t len = rockblock_read(buf, buf_size);

    if (len > 0)
        printf("<< %s\n", buf);
    else
        printf("<< (no response)\n");

    // Check for OK anywhere in response
    return (strstr(buf, "OK") != NULL);
}

// ─── main ─────────────────────────────────────────────────────────────────────

int main()
{
    stdio_init_all();

    // Init UART1 for RockBLOCK
    uart_init(UART_ID, BAUD_RATE);
    gpio_set_function(UART_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART_RX_PIN, GPIO_FUNC_UART);

    // Wait for USB serial and modem power-on
    sleep_ms(3000);

    printf("RockBLOCK test starting...\n");
    printf("UART1 TX=GP%d  RX=GP%d  BAUD=%d\n\n",
           UART_TX_PIN, UART_RX_PIN, BAUD_RATE);

    char buf[RESPONSE_BUF_SIZE];

    // ── Step 1: Basic AT handshake ────────────────────────────────────────────
    printf("--- AT handshake ---\n");
    if (!rockblock_cmd("AT", buf, sizeof(buf)))
    {
        printf("ERROR: No OK from modem. Check wiring and power.\n");
    }

    // ── Step 2: Disable flow control ─────────────────────────────────────────
    // AT&K0 disables RTS/CTS hardware flow control.
    // Required if you are not wiring the flow control pins.
    printf("--- Disable flow control ---\n");
    rockblock_cmd("AT&K0", buf, sizeof(buf));

    // ── Step 3: Echo off ──────────────────────────────────────────────────────
    // ATE0 stops the modem from echoing commands back — cleaner responses.
    printf("--- Echo off ---\n");
    rockblock_cmd("ATE0", buf, sizeof(buf));

    // ── Step 4: Check signal strength ─────────────────────────────────────────
    // AT+CSQ returns +CSQ:<rssi> where rssi 0-5 (5 = best).
    // 0 = no signal, wait until you see 1 or higher before sending SBD.
    printf("--- Signal strength ---\n");
    rockblock_cmd("AT+CSQ", buf, sizeof(buf));

    // ── Main loop ─────────────────────────────────────────────────────────────
    while (true)
    {
        printf("\n--- AT ping ---\n");
        rockblock_cmd("AT", buf, sizeof(buf));

        printf("--- Signal ---\n");
        rockblock_cmd("AT+CSQ", buf, sizeof(buf));

        printf("----\n");
        sleep_ms(10000);
    }

    return 0;
}