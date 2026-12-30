#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_system.h"
#include "esp_attr.h"
#include "esp_task_wdt.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_wifi.h"
#include "mqtt_client.h"


#define LED_PIN GPIO_NUM_2
#define BTN_PIN GPIO_NUM_25
#define MAX_CRASHES 3
#define HANG_PIN GPIO_NUM_26

RTC_NOINIT_ATTR int crash_count;
RTC_NOINIT_ATTR char last_event[32];

const char *get_reason_name(esp_reset_reason_t reason)
{
    switch(reason)
    {
        case ESP_RST_POWERON    : return "Power On";
        case ESP_RST_SW         : return "Software Restart";
        case ESP_RST_PANIC      : return "Crash";
        case ESP_RST_INT_WDT    : return "Watchdog Interrupt";
        case ESP_RST_TASK_WDT   : return "Task Watchdog";
        case ESP_RST_BROWNOUT   : return "Low Voltage";
        default                 : return "Other";
    }
}

void mqtt_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if(id == MQTT_EVENT_CONNECTED)
    {
        esp_mqtt_client_handle_t client = ((esp_mqtt_event_handle_t)data) -> client;

        char msg[128];
        snprintf(msg, sizeof(msg), "Reason : %s, Count %d, Event : %s", 
                                    get_reason_name(esp_reset_reason()), crash_count, last_event);

        esp_mqtt_client_publish(client, "crashrec7391/report", msg, 0, 1, 1);
        printf("Report sent : %s\n", msg);
    }
}

void start_mqtt(void)
{
    static esp_mqtt_client_handle_t client = NULL;
    if(client != NULL)
        return;                             //start only once

    esp_mqtt_client_config_t cfg = {
        .broker.address.uri = "mqtt://broker.hivemq.com:1883",
    };
    client = esp_mqtt_client_init(&cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_handler, NULL);
    esp_mqtt_client_start(client);
}

void wifi_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if(base == WIFI_EVENT && id == WIFI_EVENT_STA_START)
    {
        esp_wifi_connect();                 //wifi is ready to connect
    }
    else if(base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED)
    {
        esp_wifi_connect();                 //lost; try again
    }
    else if(base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
    {
        printf("Wifi Connected\n");
        start_mqtt();
    }
}

void connect_wifi(void)
{
    nvs_flash_init();                       //stprage that wifi needs
    esp_netif_init();                       //start networking
    esp_event_loop_create_default();        //start the event system
    esp_netif_create_default_wifi_sta();    //ESP32 joins a network

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);                    //start the wifi driver

    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_handler, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_handler, NULL);

    wifi_config_t wifi = {
        .sta = {.ssid = "Wokwi-GUEST", .password = ""},
    };

    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi);
    esp_wifi_start();
}

void app_main(void)
{
    printf("Reset reason : %s\n", get_reason_name(esp_reset_reason()));
    esp_reset_reason_t reason = esp_reset_reason();

    if(reason == ESP_RST_POWERON || reason == ESP_RST_BROWNOUT)
    {
        crash_count = 0;
        strcpy(last_event, "None");
    }
    else if(reason == ESP_RST_INT_WDT || reason == ESP_RST_PANIC || reason == ESP_RST_TASK_WDT)
    {
        crash_count++;
    }
    printf("Crash count : %d\n", crash_count);
    printf("Last event : %s\n", last_event);

    gpio_reset_pin(LED_PIN);
    gpio_set_direction(LED_PIN, GPIO_MODE_OUTPUT);

    gpio_reset_pin(BTN_PIN);
    gpio_set_direction(BTN_PIN, GPIO_MODE_INPUT);
    gpio_set_pull_mode(BTN_PIN, GPIO_PULLUP_ONLY);

    gpio_reset_pin(HANG_PIN);
    gpio_set_direction(HANG_PIN, GPIO_MODE_INPUT);
    gpio_set_pull_mode(HANG_PIN, GPIO_PULLUP_ONLY);

    esp_task_wdt_config_t wdt = {
        .timeout_ms = 5000,
        .idle_core_mask = (1 << 0),
        .trigger_panic = true,
    };
    esp_task_wdt_reconfigure(&wdt);

    connect_wifi();
    if(crash_count >= MAX_CRASHES)
    {
        printf("SAFE MODE\n");
        while(1)
        {
            gpio_set_level(LED_PIN, 1);
            vTaskDelay(pdMS_TO_TICKS(100));
            gpio_set_level(LED_PIN, 0);
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }

    int state = 0;
    while(1)
    {
        if(gpio_get_level(BTN_PIN) == 0)                //button 1 : crash
        {
            printf("CRASHING NOW....\n");
            strcpy(last_event, "Reading Sensor");
            abort();
        }

        if(gpio_get_level(HANG_PIN) == 0)               //button 2 : code stuck
        {
            printf("PROGRAM STUCK!\n");
            strcpy(last_event, "Sending data");
            while(1)
            {

            }
        }
        state = !state;                                 //LED blinking
        gpio_set_level(LED_PIN, state);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
