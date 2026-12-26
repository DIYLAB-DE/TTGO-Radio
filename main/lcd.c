// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include <string.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_st7789.h"
#include "esp_log.h"
#include "esp_rom_gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "soc/gpio_sig_map.h"
#include "soc/spi_periph.h"

#include "board.h"
#include "gfx.h"
#include "lcd.h"

#define GAP_X         40            ///< offset of the glass in the memory of the ST7789, landscape format
#define GAP_Y         53            ///< vertical offset
#define GAP_Y_FLIP    52            ///< vertical offset with a rotated picture
#define READ_HZ       (2500 * 1000) ///< read clock. Up to 4 MHz every pixel arrived correctly, from 6 MHz on they did not
#define READ_PX       60            ///< pixels per read, divides LCD_WIDTH without remainder
#define READ_PX_BYTES 3             ///< when reading, the ST7789 always returns three bytes per pixel
#define CMD_CASET     0x2A          ///< select the column range
#define CMD_RASET     0x2B          ///< select the row range
#define CMD_RAMRD     0x2E          ///< read the display memory

static const char *TAG = "lcd";
static esp_lcd_panel_handle_t s_panel;
static SemaphoreHandle_t s_done;
static spi_device_handle_t s_read; ///< second access to the same display with a lower clock
static int s_gap_y = GAP_Y;

// Called when the pixel data of an lcd_blit has been sent completely.
static bool on_color_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *e, void *ctx)
{
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(s_done, &woken);
    return woken == pdTRUE;
}

void lcd_blit(int x, int y, int w, int h, const uint16_t *px)
{
    if (!s_panel)
        return;
    if (esp_lcd_panel_draw_bitmap(s_panel, x, y, x + w, y + h, px) == ESP_OK)
        xSemaphoreTake(s_done, pdMS_TO_TICKS(500)); // gfx reuses the buffer right away
}

void lcd_set_flip(bool flip)
{
    // Landscape format. The 135x240 glass sits in the middle of the 240x320 memory of the ST7789, hence the offsets.
    esp_lcd_panel_swap_xy(s_panel, true);
    esp_lcd_panel_mirror(s_panel, !flip, flip);
    s_gap_y = flip ? GAP_Y_FLIP : GAP_Y;
    esp_lcd_panel_set_gap(s_panel, GAP_X, s_gap_y);
}

// Sends a command with at most four bytes of data over the read access.
static bool read_cmd(uint8_t cmd, const uint8_t *data, int len)
{
    spi_transaction_t t = { .flags = SPI_TRANS_USE_TXDATA, .length = 8, .tx_data = { cmd } };
    gpio_set_level(PIN_LCD_DC, 0);
    bool ok = spi_device_polling_transmit(s_read, &t) == ESP_OK;
    gpio_set_level(PIN_LCD_DC, 1);
    if (ok && len > 0)
    {
        memcpy(t.tx_data, data, (size_t)len);
        t.length = 8 * (size_t)len;
        ok = spi_device_polling_transmit(s_read, &t) == ESP_OK;
    }
    return ok;
}

// Selects the row and reads it. Chip select must stay active from here to the last pixel, otherwise the display starts again from the beginning.
static bool read_pixels(int y, uint16_t *px)
{
    const int x0 = GAP_X, x1 = GAP_X + LCD_WIDTH - 1, row = y + s_gap_y;
    const uint8_t cols[] = { (uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1 };
    const uint8_t rows[] = { (uint8_t)(row >> 8), (uint8_t)row, (uint8_t)(row >> 8), (uint8_t)row };
    if (!read_cmd(CMD_CASET, cols, sizeof cols) || !read_cmd(CMD_RASET, rows, sizeof rows) || !read_cmd(CMD_RAMRD, NULL, 0))
        return false;

    // The first byte after the command is a dummy byte
    spi_transaction_t dummy = { .flags = SPI_TRANS_USE_RXDATA, .rxlength = 8 };
    if (spi_device_polling_transmit(s_read, &dummy) != ESP_OK)
        return false;
    WORD_ALIGNED_ATTR uint8_t raw[READ_PX * READ_PX_BYTES];
    for (int x = 0; x < LCD_WIDTH; x += READ_PX)
    {
        spi_transaction_t t = { .rxlength = 8 * sizeof raw, .rx_buffer = raw };
        if (spi_device_polling_transmit(s_read, &t) != ESP_OK)
            return false;
        for (int i = 0; i < READ_PX; i++)
        {
            const uint8_t *p = raw + i * READ_PX_BYTES;
            px[x + i] = RGB(p[0], p[1], p[2]);
        }
    }
    return true;
}

bool lcd_read_row(int y, uint16_t *px)
{
    if (!s_read || spi_device_acquire_bus(s_read, portMAX_DELAY) != ESP_OK)
        return false;
    // The drawing access switches DC to output only during its transfers
    gpio_set_direction(PIN_LCD_DC, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_LCD_CS, 0);
    esp_rom_gpio_connect_out_signal(PIN_LCD_CS, SIG_GPIO_OUT_IDX, false, false);
    bool ok = read_pixels(y, px);
    // Back to the drawing access. It is the first device registered on the bus and therefore has chip select signal 0.
    esp_rom_gpio_connect_out_signal(PIN_LCD_CS, spi_periph_signal[SPI2_HOST].spics_out[0], false, false);
    gpio_set_direction(PIN_LCD_DC, GPIO_MODE_DISABLE);
    spi_device_release_bus(s_read);
    return ok;
}

void lcd_backlight(int percent)
{
    if (percent < 0)
        percent = 0;
    if (percent > 100)
        percent = 100;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, (uint32_t)(255 * percent / 100));
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void lcd_init(bool flip, int brightness)
{
    s_done = xSemaphoreCreateBinary();

    ledc_timer_config_t tcfg = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_8_BIT,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ledc_timer_config(&tcfg);
    ledc_channel_config_t ccfg = {
        .gpio_num = PIN_LCD_BL,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
    };
    ledc_channel_config(&ccfg);

    spi_bus_config_t bus = {
        .sclk_io_num = PIN_LCD_SCLK,
        .mosi_io_num = PIN_LCD_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_WIDTH * 4 * 2,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_io_spi_config_t io_cfg = {
        .dc_gpio_num = PIN_LCD_DC,
        .cs_gpio_num = PIN_LCD_CS,
        .pclk_hz = 40 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 4,
        .on_color_trans_done = on_color_done,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_cfg, &io));

    esp_lcd_panel_dev_config_t pcfg = {
        .reset_gpio_num = PIN_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &pcfg, &s_panel));

    // Reading uses the same data line. lcd_read_row() operates chip select manually, because the pin already belongs to the drawing access.
    spi_device_interface_config_t rcfg = {
        .mode = 0,
        .clock_speed_hz = READ_HZ,
        .spics_io_num = -1,
        .flags = SPI_DEVICE_HALFDUPLEX | SPI_DEVICE_3WIRE,
        .queue_size = 1,
    };
    if (spi_bus_add_device(SPI2_HOST, &rcfg, &s_read) != ESP_OK)
        ESP_LOGW(TAG, "Rücklesen des Displays nicht möglich");
    esp_lcd_panel_reset(s_panel);
    esp_lcd_panel_init(s_panel);
    esp_lcd_panel_invert_color(s_panel, true); // IPS panel
    lcd_set_flip(flip);
    gfx_fill(0, 0, LCD_WIDTH, LCD_HEIGHT, 0);
    esp_lcd_panel_disp_on_off(s_panel, true);
    lcd_backlight(brightness);
    ESP_LOGI(TAG, "Display bereit (%s, Helligkeit %d %%)", flip ? "gedreht" : "normal", brightness);
}
