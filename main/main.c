// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

// TTGO-Radio: internet radio with Bluetooth output on the LilyGO TTGO T-Display.
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "I18n.h"
#include "app.h"
#include "board.h"
#include "bt_audio.h"
#include "console.h"
#include "lcd.h"
#include "net.h"
#include "radio.h"
#include "settings.h"
#include "web.h"

static const char *TAG = "main";

static void heap(const char *when)
{
    ESP_LOGI(TAG, "Heap %-18s frei %6u, größter Block %6u", when,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_DEFAULT),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT));
}

static void on_bt_key(bt_key_t key)
{
    switch (key)
    {
    case BT_KEY_NEXT: app_post(EV_NEXT, 0); break;
    case BT_KEY_PREV: app_post(EV_PREV, 0); break;
    case BT_KEY_PLAY: app_post(EV_PLAY, 0); break;
    case BT_KEY_PAUSE:
    case BT_KEY_STOP: app_post(EV_STOP, 0); break;
    }
}

static void on_bt_volume(void)
{
    app_post(EV_BT_VOLUME, 0);
}

void app_main(void)
{
    ESP_LOGI(TAG, APP_NAME " " APP_VERSION);
    heap("beim Start");
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        e = nvs_flash_init();
    }
    ESP_ERROR_CHECK(e);

    settings_init();
    I18n_setLanguage(settings_ui_language());
    lcd_init(settings_flip(), settings_brightness());
    radio_init(); // large buffers first, while the heap is in one piece
    heap("nach Puffern");
    bt_audio_init(radio_pcm_read, on_bt_key, on_bt_volume);
    heap("nach Bluetooth");
    net_init();
    heap("nach WLAN-Start");
    web_start();
    console_start();
    app_start();
    heap("alles gestartet");
}
