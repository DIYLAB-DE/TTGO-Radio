// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"

#include "board.h"
#include "net.h"

static const char *TAG = "net";

static esp_netif_t *s_sta, *s_ap;
static volatile net_state_t s_state = NET_OFF;
static volatile net_try_t s_try = NET_TRY_NONE;
static volatile bool s_ap_mode;
static bool s_have_cred;
static int s_try_fails;
static char s_ip[16];
static char s_ssid[33];
static char s_mac[18];
static esp_timer_handle_t s_retry;

net_state_t net_state(void)
{
    return s_state;
}

net_try_t net_try_state(void)
{
    return s_try;
}

const char *net_ip(void)
{
    return s_ip;
}

const char *net_ssid(void)
{
    return s_ssid;
}

bool net_has_credentials(void)
{
    return s_have_cred;
}

const char *net_ap_ssid(void)
{
    return APP_NAME;
}

const char *net_mac(void)
{
    return s_mac;
}

int net_rssi(void)
{
    int rssi = 0;
    if (s_state != NET_CONNECTED || esp_wifi_sta_get_rssi(&rssi) != ESP_OK)
        return 0;
    return rssi;
}

static void retry_cb(void *arg)
{
    if (!s_ap_mode || s_try == NET_TRY_RUNNING)
        esp_wifi_connect();
}

static void on_wifi(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (id == WIFI_EVENT_STA_START)
    {
        if (s_have_cred && !s_ap_mode)
        {
            esp_wifi_connect();
        }
    }
    else if (id == WIFI_EVENT_STA_DISCONNECTED)
    {
        wifi_event_sta_disconnected_t *d = data;
        s_ip[0] = 0;
        if (s_ap_mode)
        {
            if (s_try == NET_TRY_RUNNING)
            {
                ESP_LOGW(TAG, "Test-Verbindung fehlgeschlagen (Grund %d)", d->reason);
                if (++s_try_fails >= 3)
                    s_try = NET_TRY_FAILED;
                else
                    esp_timer_start_once(s_retry, 1000 * 1000);
            }
            return;
        }
        ESP_LOGW(TAG, "WLAN getrennt (Grund %d), neuer Versuch", d->reason);
        s_state = NET_CONNECTING;
        esp_timer_stop(s_retry);
        esp_timer_start_once(s_retry, 3000 * 1000);
    }
}

static void on_ip(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    ip_event_got_ip_t *e = data;
    snprintf(s_ip, sizeof s_ip, IPSTR, IP2STR(&e->ip_info.ip));
    ESP_LOGI(TAG, "verbunden mit '%s', Adresse %s", s_ssid, s_ip);
    if (s_ap_mode)
        s_try = NET_TRY_OK;
    else
        s_state = NET_CONNECTED;
}

void net_start_ap(void)
{
    if (!s_ap)
        s_ap = esp_netif_create_default_wifi_ap();
    // Open access point: everything entered travels over the air unencrypted, it must only be active during setup.
    wifi_config_t ap = { 0 };
    strcpy((char *)ap.ap.ssid, APP_NAME);
    ap.ap.ssid_len = (uint8_t)strlen(APP_NAME);
    ap.ap.channel = 6;
    ap.ap.authmode = WIFI_AUTH_OPEN;
    ap.ap.max_connection = 2;

    s_ap_mode = true;
    s_try = NET_TRY_NONE;
    esp_timer_stop(s_retry);
    esp_wifi_disconnect();
    esp_wifi_set_mode(WIFI_MODE_APSTA); // STA stays on, otherwise it is not possible to search for networks
    esp_wifi_set_config(WIFI_IF_AP, &ap);
    esp_wifi_start();
    s_ip[0] = 0;
    s_state = NET_AP;
    ESP_LOGI(TAG, "Einrichtungsmodus: WLAN '%s'", APP_NAME);
}

void net_stop_ap(void)
{
    if (!s_ap_mode)
        return;
    s_ap_mode = false;
    s_try = NET_TRY_NONE;
    esp_wifi_set_mode(WIFI_MODE_STA);
    if (s_ip[0])
    {
        s_state = NET_CONNECTED; // the test connection is already up
    }
    else
    {
        s_state = s_have_cred ? NET_CONNECTING : NET_OFF;
        if (s_have_cred)
            esp_wifi_connect();
    }
}

void net_try_credentials(const char *ssid, const char *pass)
{
    wifi_config_t wc = { 0 };
    // A name of 32 characters fills the field completely, the driver then expects no terminator
    memcpy(wc.sta.ssid, ssid, strnlen(ssid, sizeof wc.sta.ssid));
    snprintf((char *)wc.sta.password, sizeof wc.sta.password, "%s", pass);
    wc.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    wc.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    wc.sta.pmf_cfg.capable = true;
    esp_wifi_disconnect();
    esp_wifi_set_config(WIFI_IF_STA, &wc); // stored permanently by the Wi-Fi driver
    snprintf(s_ssid, sizeof s_ssid, "%s", ssid);
    s_have_cred = ssid[0] != 0;
    s_try_fails = 0;
    s_ip[0] = 0;
    if (s_ap_mode)
        s_try = NET_TRY_RUNNING;
    else
        s_state = NET_CONNECTING;
    esp_wifi_connect();
}

int net_scan(net_ap_t *out, int max)
{
    if (esp_wifi_scan_start(NULL, true) != ESP_OK)
        return 0;
    uint16_t n = (uint16_t)max;
    wifi_ap_record_t *rec = calloc((size_t)max, sizeof *rec);
    if (!rec)
    {
        esp_wifi_clear_ap_list();
        return 0;
    }
    if (esp_wifi_scan_get_ap_records(&n, rec) != ESP_OK)
    {
        esp_wifi_clear_ap_list(); // otherwise the driver's result list stays allocated
        n = 0;
    }
    int k = 0;
    for (int i = 0; i < n; i++)
    {
        if (!rec[i].ssid[0])
            continue;
        bool dup = false;
        for (int j = 0; j < k; j++)
        {
            if (strcmp(out[j].ssid, (char *)rec[i].ssid) == 0)
            {
                dup = true;
            }
        }
        if (dup)
            continue;
        snprintf(out[k].ssid, sizeof out[k].ssid, "%s", (char *)rec[i].ssid);
        out[k].rssi = rec[i].rssi;
        out[k].secure = rec[i].authmode != WIFI_AUTH_OPEN;
        k++;
    }
    free(rec);
    return k;
}

void net_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    s_sta = esp_netif_create_default_wifi_sta();
    esp_netif_set_hostname(s_sta, "ttgo-radio");

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL, NULL);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_ip, NULL, NULL);
    const esp_timer_create_args_t targs = { .callback = retry_cb, .name = "wifi_retry" };
    esp_timer_create(&targs, &s_retry);

    uint8_t mac[6] = { 0 };
    esp_wifi_get_mac(WIFI_IF_STA, mac);
    snprintf(s_mac, sizeof s_mac, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3],
             mac[4], mac[5]);
    ESP_LOGI(TAG, "WLAN-MAC-Adresse: %s", s_mac);

    wifi_config_t wc = { 0 };
    esp_wifi_get_config(WIFI_IF_STA, &wc);
    s_have_cred = wc.sta.ssid[0] != 0;
    snprintf(s_ssid, sizeof s_ssid, "%s", (char *)wc.sta.ssid);

    if (s_have_cred)
    {
        s_state = NET_CONNECTING;
        esp_wifi_set_mode(WIFI_MODE_STA);
        esp_wifi_start();
        ESP_LOGI(TAG, "verbinde mit '%s' ...", s_ssid);
    }
    else
    {
        net_start_ap();
    }
}
