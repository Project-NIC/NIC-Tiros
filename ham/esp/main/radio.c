/* NIC-Tiros — Ham's SX1262: the units' shared driver (hamilton/drivers/sx1262.c) on the
 * XIAO ESP32-S3's SPI and pins. The kit's pins read on Seeed's schematics — "Wio-SX1262 for XIAO
 * V1.0" and "XIAO_ESP32S3_v1.2", the 30-pin board-to-board connector J3 on each (Wio's pin w even
 * ↔ XIAO's w/2, w odd ↔ 30 − (w − 1)/2) — and the same as Meshtastic's variant for the kit.
 * Seeed's module sheet: the TCXO fed by DIO3, 1.7–3.3 V, at least 200 mV under VCC — 1.8 V here;
 * transmit or receive set by DIO2 alone; RF_SW held high to receive and low to send, as RadioLib
 * does with Meshtastic's pins. */
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "radio.h"
#include "sx1262.h"

#define PIN_SCK 7
#define PIN_MISO 8
#define PIN_MOSI 9
#define PIN_NSS 41
#define PIN_RESET 42
#define PIN_BUSY 40
#define PIN_DIO1 39
#define PIN_RF_SW 38

static const char *TAG = "radio";
static spi_device_handle_t spi;
static struct sx sx;

static void io_xfer(void *ctx, const uint8_t *tx, uint8_t *rx, size_t n)
{
	(void)ctx;
	spi_transaction_t t = { .length = n * 8, .tx_buffer = tx, .rx_buffer = rx };
	spi_device_polling_transmit(spi, &t);
}
static int io_busy(void *ctx) { (void)ctx; return gpio_get_level(PIN_BUSY); }
static int io_dio1(void *ctx) { (void)ctx; return gpio_get_level(PIN_DIO1); }
static void io_reset(void *ctx, int level) { (void)ctx; gpio_set_level(PIN_RESET, level); }
static void io_rf_sw(void *ctx, int receive) { (void)ctx; gpio_set_level(PIN_RF_SW, receive); }
static void io_sleep(void *ctx, uint32_t ms) { (void)ctx; vTaskDelay(ms ? pdMS_TO_TICKS(ms) : 1); }  /* 1 kHz ticks */
static uint32_t io_random(void *ctx) { (void)ctx; return esp_random(); }

static const struct sx_io IO = { io_xfer, io_busy, io_dio1, io_reset, io_rf_sw, io_sleep, io_random, 0, 0x02 /* 1.8 V */ };

static struct sx_mode mode_of(const struct radio_mode *m)
{
	struct sx_mode s = { m->freq_hz, m->sf, m->bw_khz, m->power_dbm };
	return s;
}

int radio_init(const struct radio_mode *m)
{
	spi_bus_config_t bus = { .sclk_io_num = PIN_SCK, .miso_io_num = PIN_MISO, .mosi_io_num = PIN_MOSI,
				 .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 300 };
	spi_device_interface_config_t dev = { .clock_speed_hz = 8000000, .mode = 0, .spics_io_num = PIN_NSS, .queue_size = 1 };
	gpio_config_t out = { .pin_bit_mask = (1ULL << PIN_RESET) | (1ULL << PIN_RF_SW), .mode = GPIO_MODE_OUTPUT };
	gpio_config_t in = { .pin_bit_mask = (1ULL << PIN_BUSY) | (1ULL << PIN_DIO1), .mode = GPIO_MODE_INPUT };
	struct sx_mode s = mode_of(m);

	if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) || spi_bus_add_device(SPI2_HOST, &dev, &spi)) {
		return -1;
	}
	gpio_config(&out);
	gpio_config(&in);
	sx_init(&sx, &IO, &s);
	ESP_LOGI(TAG, "SX1262 at %lu Hz, SF%u, %u kHz", (unsigned long)m->freq_hz, m->sf, m->bw_khz);
	return 0;
}

int radio_set(const struct radio_mode *m)
{
	struct sx_mode s = mode_of(m);
	return sx_set(&sx, &s);
}

int radio_receive(uint8_t *buf, size_t cap, int16_t *rssi_dbm, int8_t *snr_db, uint32_t wait_ms)
{
	return sx_receive(&sx, buf, cap, rssi_dbm, snr_db, wait_ms);
}

int radio_send(const uint8_t *buf, size_t len)
{
	int r = sx_send(&sx, buf, len);
	sx_listen(&sx);                    /* back to listening at once */
	return r;
}
