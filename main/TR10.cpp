/*
 * TR10.cpp
 *
 *  Created on: dec 17, 2026
 *      Author: dig
 * 
 * interface to TR10 heatpump
 */

// #define LOG_LOCAL_LEVEL ESP_LOG_ERROR

#include "TR10.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "sensirionTask.h"
#include "settings.h"

#define TAG "TR10"

thermostatStatus_t thermostatStatus;

#define TR10PWM_PIN 	GPIO_NUM_47  (pulse) 
#define TR10_ON_PIN 	GPIO_NUM_48	 (pot)	

#define LEDC_TIMER		LEDC_TIMER_1
#define LEDC_MODE		LEDC_LOW_SPEED_MODE
#define LEDC_CHANNEL	LEDC_CHANNEL_1
#define LEDC_DUTY_RES 	LEDC_TIMER_13_BIT // Set duty resolution to 13 bits
#define LEDC_DUTYMAX   (2 ** 13)              

#define LEDC_FREQUENCY	(4000)          // Frequency in Hertz. Set frequency at 4 kHz

// Simulates SMT172 used by TR10 room-module. Outpus a 4kHZ PWM signal with dutycycle 0.32 + 0.0047 * T (in celcius)

void PWMoutputInit(void)
{
    // Prepare and then apply the LEDC PWM timer configuration
    ledc_timer_config_t ledc_timer = {};
    ledc_timer.speed_mode = LEDC_MODE,
    ledc_timer.timer_num = LEDC_TIMER;  // timer 0 used by backlight
    ledc_timer.duty_resolution = LEDC_DUTY_RES;
    ledc_timer.freq_hz = LEDC_FREQUENCY; // Set output frequency at 4 kHz
    ledc_timer.clk_cfg = LEDC_AUTO_CLK;
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));

    // Prepare and then apply the LEDC PWM channel configuration
    ledc_channel_config_t ledc_channel = {};
    ledc_channel.speed_mode = LEDC_MODE;
    ledc_channel.channel = LEDC_CHANNEL;  // 0 used by backlight
    ledc_channel.timer_sel = LEDC_TIMER;
    ledc_channel.intr_type = LEDC_INTR_DISABLE;
    ledc_channel.gpio_num = TR10PWM_PIN;
    ledc_channel.duty = 50, // Set duty to 50%
    ledc_channel.hpoint = 0;
    ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));
}

void PWMsetDuty (float duty)
{
    if (duty > 100)
        duty = 100.0;
   
	uint32_t dutyVal = (duty * (LEDC_DUTYMAX - 1)) / 100;
    ESP_ERROR_CHECK(ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, dutyVal));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_MODE, LEDC_CHANNEL));

    ESP_LOGI(TAG, "PWM duty set to %1.2f%%", duty);
}

void setTR10temperature (float temperature)  {
	float duty = 32 + 0.47 * temperature; // in percent
	PWMsetDuty( duty);
}

void TR10_On() {
	if (userSettings.TR10_On) {
		gpio_set_level(TR10_ON_PIN, true);
		thermostatStatus = HEATING_ON;
	} else
		thermostatStatus = THERMOSTATOFF;
}

void TR10_Off(void) {
	gpio_set_level(TR10_ON_PIN, false;
	thermostatStatus = THERMOSTATOFF;
}

//  fools TR10 in room unit
// eg if TR10 is set to 20 and you want to set room temperature to 21 report to TR10 that measured temperature is 1 degree lower.

void updateTR10(float temperature) {
	float delta = userSettings.temperatureSetpoint - userSettings.TR10setting;
	setTR10temperature ( temperature -delta);
}
