// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Wi-Fi radio. See wifi.h.
//
// ESP-IDF's Wi-Fi driver works in the background and reports through events:
// "disconnected", "got an address". handle_event() receives them in ESP-IDF's
// event task and passes the outcome of an attempt to connect on to
// wifi_connect(), which waits for it in the task of the caller. An event
// group is the mailbox between the two.
//
// The driver is told to keep nothing in flash memory; see the note below.

#include "wifi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "sdkconfig.h"

// MeshCore keeps its settings in the nvs area of the flash memory. Wi-Fi
// would by default open that area too, and its start-up code erases the
// area when it cannot read it. PLUGH must never get there, so the build
// stops when either of the two options that lead to it is on. They are
// switched off in sdkconfig.defaults; after changing that file, remove
// sdkconfig and build again.
#if CONFIG_ESP_PHY_CALIBRATION_AND_DATA_STORAGE
#error "Set CONFIG_ESP_PHY_CALIBRATION_AND_DATA_STORAGE=n: PLUGH must not use the nvs area."
#endif
#if CONFIG_ESP_WIFI_NVS_ENABLED
#error "Set CONFIG_ESP_WIFI_NVS_ENABLED=n: PLUGH must not use the nvs area."
#endif

// How long wifi_connect() waits for the network to answer.
#define CONNECT_TIMEOUT_MS      15000

// How long to let the driver finish ending the previous connection.
#define DISCONNECT_SETTLE_MS    200

// Most networks a scan reads from the driver.
#define SCAN_RECORDS_MAXIMUM    30

// What the event handler reports to wifi_connect().
#define CONNECTED_BIT           (1 << 0)
#define FAILED_BIT              (1 << 1)

static bool s_prepared;         // the driver is initialised
static bool s_started;          // the radio is on
static bool s_connected;
static EventGroupHandle_t s_events;
static uint8_t s_failure_reason;
static char s_ssid[WIFI_SSID_BYTES];
static char s_address[WIFI_ADDRESS_BYTES];

// Clears what is known about the connection: there is none.
static void forget_connection(void)
{
    s_connected = false;
    s_ssid[0] = '\0';
    s_address[0] = '\0';
}

// Runs in the event task of ESP-IDF whenever the driver has news.
static void handle_event(void *unused, esp_event_base_t base, int32_t id, void *data)
{
    (void)unused;

    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *event = data;
        forget_connection();
        // Leaving a network because PLUGH asked for it is not a failure.
        if (event->reason != WIFI_REASON_ASSOC_LEAVE) {
            s_failure_reason = event->reason;
            xEventGroupSetBits(s_events, FAILED_BIT);
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *event = data;
        esp_ip4addr_ntoa(&event->ip_info.ip, s_address, sizeof(s_address));
        s_connected = true;
        xEventGroupSetBits(s_events, CONNECTED_BIT);
    }
}

// Initialises the network stack and the driver, once.
static bool prepare(void)
{
    if (s_prepared) {
        return true;
    }

    s_events = xEventGroupCreate();
    if (s_events == NULL) {
        return false;
    }
    if (esp_netif_init() != ESP_OK || esp_event_loop_create_default() != ESP_OK) {
        return false;
    }
    if (esp_netif_create_default_wifi_sta() == NULL) {
        return false;
    }

    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    config.nvs_enable = 0;      // see the note at the top of this file
    if (esp_wifi_init(&config) != ESP_OK) {
        return false;
    }

    bool ready =
        esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, handle_event, NULL) == ESP_OK &&
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, handle_event, NULL) == ESP_OK &&
        esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK &&
        esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK;
    s_prepared = ready;
    return ready;
}

bool wifi_start(void)
{
    if (s_started) {
        return true;
    }
    if (!prepare()) {
        printf("Wi-Fi: could not initialise.\n");
        return false;
    }

    esp_err_t err = esp_wifi_start();
    if (err != ESP_OK) {
        printf("Wi-Fi: could not start: %s\n", esp_err_to_name(err));
        return false;
    }
    s_started = true;
    return true;
}

void wifi_stop(void)
{
    if (!s_started) {
        return;
    }
    esp_wifi_stop();
    s_started = false;
    forget_connection();
}

// True when `networks` already has a network of this name.
static bool is_listed(const wifi_network_t *networks, int count, const char *ssid)
{
    for (int i = 0; i < count; i++) {
        if (strcmp(networks[i].ssid, ssid) == 0) {
            return true;
        }
    }
    return false;
}

int wifi_scan(wifi_network_t *networks, int maximum)
{
    if (!wifi_start()) {
        return -1;
    }

    // Waits until the scan is done. The driver sorts by signal strength.
    if (esp_wifi_scan_start(NULL, true) != ESP_OK) {
        return -1;
    }

    uint16_t record_count = SCAN_RECORDS_MAXIMUM;
    wifi_ap_record_t *records = calloc(record_count, sizeof(wifi_ap_record_t));
    if (records == NULL) {
        esp_wifi_clear_ap_list();
        return -1;
    }
    if (esp_wifi_scan_get_ap_records(&record_count, records) != ESP_OK) {
        free(records);
        return -1;
    }

    int count = 0;
    for (int i = 0; i < record_count && count < maximum; i++) {
        const char *ssid = (const char *)records[i].ssid;
        if (ssid[0] == '\0' || strlen(ssid) >= WIFI_SSID_BYTES || is_listed(networks, count, ssid)) {
            continue;
        }
        strcpy(networks[count].ssid, ssid);
        networks[count].signal_dbm = records[i].rssi;
        networks[count].secured = records[i].authmode != WIFI_AUTH_OPEN;
        count++;
    }
    free(records);
    return count;
}

// Translates the reason the driver gives for a failed connection to what
// the player needs to know. Access points report a wrong password in several
// ways; all of those count as a wrong password.
static wifi_result_t result_for_reason(uint8_t reason)
{
    switch (reason) {
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_MIC_FAILURE:
        return WIFI_RESULT_WRONG_PASSWORD;
    case WIFI_REASON_NO_AP_FOUND:
        return WIFI_RESULT_NOT_FOUND;
    default:
        return WIFI_RESULT_FAILED;
    }
}

wifi_result_t wifi_connect(const char *ssid, const char *password)
{
    if (strlen(ssid) >= WIFI_SSID_BYTES || strlen(password) >= WIFI_PASSWORD_BYTES) {
        return WIFI_RESULT_FAILED;
    }
    if (!wifi_start()) {
        return WIFI_RESULT_FAILED;
    }

    // End the connection there may be, and forget its news.
    esp_wifi_disconnect();
    vTaskDelay(pdMS_TO_TICKS(DISCONNECT_SETTLE_MS));
    forget_connection();
    xEventGroupClearBits(s_events, CONNECTED_BIT | FAILED_BIT);

    wifi_config_t config = { 0 };
    memcpy(config.sta.ssid, ssid, strlen(ssid));
    memcpy(config.sta.password, password, strlen(password));
    if (esp_wifi_set_config(WIFI_IF_STA, &config) != ESP_OK || esp_wifi_connect() != ESP_OK) {
        return WIFI_RESULT_FAILED;
    }

    EventBits_t news = xEventGroupWaitBits(s_events, CONNECTED_BIT | FAILED_BIT, pdFALSE, pdFALSE,
                                           pdMS_TO_TICKS(CONNECT_TIMEOUT_MS));
    if (news & CONNECTED_BIT) {
        strcpy(s_ssid, ssid);
        return WIFI_RESULT_CONNECTED;
    }

    // Stop trying. A failure has a reason; no news at all is a timeout.
    esp_wifi_disconnect();
    forget_connection();
    return (news & FAILED_BIT) ? result_for_reason(s_failure_reason) : WIFI_RESULT_FAILED;
}

void wifi_disconnect(void)
{
    if (!s_started) {
        return;
    }
    esp_wifi_disconnect();
    forget_connection();
}

bool wifi_is_connected(void)
{
    return s_connected;
}

const char *wifi_connected_ssid(void)
{
    return s_ssid;
}

const char *wifi_address(void)
{
    return s_address;
}
