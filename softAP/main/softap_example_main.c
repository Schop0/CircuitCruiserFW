/*  WiFi softAP Example

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_mac.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "lwip/err.h"
#include "lwip/sys.h"

#include "driver/gpio.h"
#include "lwip/sockets.h"

/* The examples use WiFi configuration that you can set via project configuration menu.

   If you'd rather not, just change the below entries to strings with
   the config you want - ie #define EXAMPLE_WIFI_SSID "mywifissid"
*/
#define EXAMPLE_ESP_WIFI_SSID      CONFIG_ESP_WIFI_SSID
#define EXAMPLE_ESP_WIFI_PASS      CONFIG_ESP_WIFI_PASSWORD
#define EXAMPLE_ESP_WIFI_CHANNEL   CONFIG_ESP_WIFI_CHANNEL
#define EXAMPLE_MAX_STA_CONN       CONFIG_ESP_MAX_STA_CONN

#if CONFIG_ESP_GTK_REKEYING_ENABLE
#define EXAMPLE_GTK_REKEY_INTERVAL CONFIG_ESP_GTK_REKEY_INTERVAL
#else
#define EXAMPLE_GTK_REKEY_INTERVAL 0
#endif

static const char *TAG = "wifi softAP";

static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                                    int32_t event_id, void* event_data)
{
    if (event_id == WIFI_EVENT_AP_STACONNECTED) {
        wifi_event_ap_staconnected_t* event = (wifi_event_ap_staconnected_t*) event_data;
        ESP_LOGI(TAG, "station "MACSTR" join, AID=%d",
                 MAC2STR(event->mac), event->aid);
    } else if (event_id == WIFI_EVENT_AP_STADISCONNECTED) {
        wifi_event_ap_stadisconnected_t* event = (wifi_event_ap_stadisconnected_t*) event_data;
        ESP_LOGI(TAG, "station "MACSTR" leave, AID=%d, reason=%d",
                 MAC2STR(event->mac), event->aid, event->reason);
    }
}

void wifi_init_softap(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        NULL));

    wifi_config_t wifi_config = {
        .ap = {
            .ssid = EXAMPLE_ESP_WIFI_SSID,
            .ssid_len = strlen(EXAMPLE_ESP_WIFI_SSID),
            .channel = EXAMPLE_ESP_WIFI_CHANNEL,
            .password = EXAMPLE_ESP_WIFI_PASS,
            .max_connection = EXAMPLE_MAX_STA_CONN,
#ifdef CONFIG_ESP_WIFI_SOFTAP_SAE_SUPPORT
            .authmode = WIFI_AUTH_WPA3_PSK,
            .sae_pwe_h2e = WPA3_SAE_PWE_BOTH,
#else /* CONFIG_ESP_WIFI_SOFTAP_SAE_SUPPORT */
            .authmode = WIFI_AUTH_WPA2_PSK,
#endif
            .pmf_cfg = {
                    .required = true,
            },
#ifdef CONFIG_ESP_WIFI_BSS_MAX_IDLE_SUPPORT
            .bss_max_idle_cfg = {
                .period = WIFI_AP_DEFAULT_MAX_IDLE_PERIOD,
                .protected_keep_alive = 1,
            },
#endif
            .gtk_rekey_interval = EXAMPLE_GTK_REKEY_INTERVAL,
        },
    };
    if (strlen(EXAMPLE_ESP_WIFI_PASS) == 0) {
        wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "wifi_init_softap finished. SSID:%s password:%s channel:%d",
             EXAMPLE_ESP_WIFI_SSID, EXAMPLE_ESP_WIFI_PASS, EXAMPLE_ESP_WIFI_CHANNEL);
}

#define GPIO_ENABLE_5V             GPIO_NUM_40
#define GPIO_MOTOR_CONTROL_1       GPIO_NUM_48
#define GPIO_MOTOR_CONTROL_2       GPIO_NUM_38
#define GPIO_COLOUR_SENSOR_LEDS_ON GPIO_NUM_47

#define PORT 3333

void set_power_on(void) {
    gpio_set_level(GPIO_ENABLE_5V, 1);
    ESP_LOGI(TAG, "Power 5V ON");
}

void set_power_off(void) {
    gpio_set_level(GPIO_ENABLE_5V, 0);
    ESP_LOGI(TAG, "Power 5V OFF");
}

void set_leds_on(void) {
    gpio_set_level(GPIO_COLOUR_SENSOR_LEDS_ON, 1);
    ESP_LOGI(TAG, "Colour sensor LEDs ON");
}

void set_leds_off(void) {
    gpio_set_level(GPIO_COLOUR_SENSOR_LEDS_ON, 0);
    ESP_LOGI(TAG, "Colour sensor LEDs OFF");
}

void set_motor_forward(void) {
    gpio_set_level(GPIO_MOTOR_CONTROL_1, 1);
    gpio_set_level(GPIO_MOTOR_CONTROL_2, 0);
    ESP_LOGI(TAG, "Motor set to forward");
}

void set_motor_reverse(void) {
    gpio_set_level(GPIO_MOTOR_CONTROL_1, 0);
    gpio_set_level(GPIO_MOTOR_CONTROL_2, 1);
    ESP_LOGI(TAG, "Motor set to reverse");
}

void set_motor_stop(void) {
    gpio_set_level(GPIO_MOTOR_CONTROL_1, 0);
    gpio_set_level(GPIO_MOTOR_CONTROL_2, 0);
    ESP_LOGI(TAG, "Motor stopped");
}

void tcp_server_task(void *pvParameters)
{
    ESP_LOGI(TAG, "tcp_server_task started");
    int listen_sock, sock;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_addr_len = sizeof(client_addr);
    char rx_buffer[64];

    listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    bind(listen_sock, (struct sockaddr *)&server_addr, sizeof(server_addr));
    listen(listen_sock, 1);

    ESP_LOGI(TAG, "TCP server listening on port %d", PORT);

    while (1) {
        sock = accept(listen_sock, (struct sockaddr *)&client_addr, &client_addr_len);
        int len = recv(sock, rx_buffer, sizeof(rx_buffer) - 1, 0);
        if (len > 0) {
            rx_buffer[len] = 0;
            struct {
                const char *cmd;
                void (*action)(void);
            } commands[] = {
                { "forward",   set_motor_forward },
                { "reverse",   set_motor_reverse },
                { "stop",      set_motor_stop },
                { "leds_on",   set_leds_on },
                { "leds_off",  set_leds_off },
                { "power_on",  set_power_on },
                { "power_off", set_power_off }
            };

            bool handled = false;
            for (size_t i = 0; i < sizeof(commands)/sizeof(commands[0]); ++i) {
                if (strstr(rx_buffer, commands[i].cmd)) {
                    commands[i].action();
                    handled = true;
                    break;
                }
            }
            if (!handled) {
                ESP_LOGW(TAG, "Unknown command: %s", rx_buffer);
            }
        }
        close(sock);
    }
}

void circuitcruiser_init(void)
{
    // Initialize GPIOs
    const gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << GPIO_ENABLE_5V)
                | (1ULL << GPIO_COLOUR_SENSOR_LEDS_ON)
                | (1ULL << GPIO_MOTOR_CONTROL_1)
                | (1ULL << GPIO_MOTOR_CONTROL_2)
                ,
        .mode = GPIO_MODE_OUTPUT,
    };
    if (gpio_config(&io_conf) == ESP_OK) {
        ESP_LOGI(TAG, "GPIO outputs initialized");
    } else {
        ESP_LOGE(TAG, "Failed to initialize GPIO outputs");
    }

    // Configure outputs
    if (gpio_set_direction(GPIO_ENABLE_5V, GPIO_MODE_OUTPUT) == ESP_OK) {
        ESP_LOGI(TAG, "Configured GPIO %d for 5V enable", GPIO_ENABLE_5V);
    } else {
        ESP_LOGE(TAG, "Failed to configure GPIO %d for 5V enable", GPIO_ENABLE_5V);
    }
    if (gpio_set_direction(GPIO_COLOUR_SENSOR_LEDS_ON, GPIO_MODE_OUTPUT) == ESP_OK) {
        ESP_LOGI(TAG, "Configured GPIO %d for colour sensor LEDs", GPIO_COLOUR_SENSOR_LEDS_ON);
    } else {
        ESP_LOGE(TAG, "Failed to configure GPIO %d for colour sensor LEDs", GPIO_COLOUR_SENSOR_LEDS_ON);
    }
    if (gpio_set_direction(GPIO_MOTOR_CONTROL_1, GPIO_MODE_OUTPUT) == ESP_OK) {
        ESP_LOGI(TAG, "Configured GPIO %d for motor control 1", GPIO_MOTOR_CONTROL_1);
    } else {
        ESP_LOGE(TAG, "Failed to configure GPIO %d for motor control 1", GPIO_MOTOR_CONTROL_1);
    }
    if (gpio_set_direction(GPIO_MOTOR_CONTROL_2, GPIO_MODE_OUTPUT) == ESP_OK) {
        ESP_LOGI(TAG, "Configured GPIO %d for motor control 2", GPIO_MOTOR_CONTROL_2);
    } else {
        ESP_LOGE(TAG, "Failed to configure GPIO %d for motor control 2", GPIO_MOTOR_CONTROL_2);
    }

    set_power_on();

    set_leds_on();

    set_motor_stop();

    // Start TCP server task
    xTaskCreate(tcp_server_task, "tcp_server", 4096, NULL, 5, NULL);
}

void app_main(void)
{
    //Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "ESP_WIFI_MODE_AP");
    wifi_init_softap();
    circuitcruiser_init();
}
