#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hardware/spi.h"
#include "pico/binary_info.h"
#include "pico/stdlib.h"

#define SPI_SPEED 1000000  // 1 MHz

#define SPI_SCK_PIN 2
#define SPI_TX_PIN 3
#define SPI_RX_PIN 4
#define SPI_CSN_PIN 5

#define SPI_FRAME_SIZE 64

static uint8_t rx_frame[SPI_FRAME_SIZE];

static void spi_slave_initialize(void);
static void print_received_frame(void);
static void print_ascii_payload(const uint8_t *payload, size_t length);
static void print_hex_dump(const uint8_t *data, size_t length);
static size_t trim_padding(const uint8_t *data, size_t length);

int main(void) {
    stdio_init_all();
    sleep_ms(2000);

    spi_slave_initialize();

    while (1) {
        memset(rx_frame, 0x00, sizeof(rx_frame));

        spi_read_blocking(spi_default, 0x00, rx_frame, SPI_FRAME_SIZE);

        print_received_frame();
    }
}

static void spi_slave_initialize(void) {
    uint clock = spi_init(spi_default, SPI_SPEED);
    spi_set_slave(spi_default, true);

    gpio_set_function(SPI_RX_PIN, GPIO_FUNC_SPI);
    gpio_set_function(SPI_CSN_PIN, GPIO_FUNC_SPI);
    gpio_set_function(SPI_SCK_PIN, GPIO_FUNC_SPI);
    gpio_set_function(SPI_TX_PIN, GPIO_FUNC_SPI);

    bi_decl(bi_4pins_with_func(SPI_RX_PIN, SPI_TX_PIN, SPI_SCK_PIN, SPI_CSN_PIN, GPIO_FUNC_SPI));
    printf("SPI initialized at %u Hz\r\n", clock);
}

static void print_received_frame(void) {
    size_t received_length = trim_padding(rx_frame, SPI_FRAME_SIZE);

    if (received_length == 0) {
        printf("Empty frame received\r\n");
        return;
    }

    printf("\r\nFrame received: %u bytes\r\n", (unsigned int)received_length);
    print_ascii_payload(rx_frame, received_length);
    print_hex_dump(rx_frame, received_length);
}

static void print_ascii_payload(const uint8_t *payload, size_t length) {
    printf("ASCII: \"");

    for (size_t i = 0; i < length; i++) {
        uint8_t value = payload[i];

        if (value >= 0x20 && value <= 0x7E) {
            printf("%c", value);
        } else {
            printf(".");
        }
    }

    printf("\"\r\n");
}

static void print_hex_dump(const uint8_t *data, size_t length) {
    printf("HEX  :");

    for (size_t i = 0; i < length; i++) {
        printf(" %02X", data[i]);
    }

    printf("\r\n");
}

static size_t trim_padding(const uint8_t *data, size_t length) {
    while (length > 0 && (data[length - 1] == 0x00 || data[length - 1] == 0xFF)) {
        length--;
    }

    return length;
}
