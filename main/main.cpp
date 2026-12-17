#include "bsp_i2c.h"
#include "lcd.h"
#include "lv_port.h"
#include <stdio.h>

#include "demos/lv_demos.h"

#include "KNMItask.h"
#include "PID.h"
#include "clockTask.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_memory_utils.h"
#include "esp_rom_sys.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"

#include "PID.h"
#include "autoCalTask.h"
#include "freertos/task.h"
#include "guiTask.h"
#include "httpsReadFile.h"
#include "i2c.h"
#include "lvgl.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "sensirionTask.h"
#include "settings.h"
#include "wifiConnect.h"

#ifdef USE_OTA // in wificonnect.h
#include "updateTask.h"
#endif

// #define NODISPLAY
//  #define PRINTSTACK

extern uint32_t LVGLcheckCntr; // esp_lvgl_port_disp.c
#define LVGLTIMEOUT 5 * 60	   // seconds

extern "C" {
// id bsp_display_brightness_set(uint32_t level);
void initLCD(void);
i2c_master_bus_handle_t *getMasterBusHandle(void);
}

esp_err_t init_spiffs(void);

#define TAG "main"

const char *dummy;

int moduleNr = 3; // sensor 3 for WTW
int rssi;
int minHeapSize;

volatile bool hpptActive; // rtos semaphore not working

TaskHandle_t guiTaskh;
TaskHandle_t SensirionTaskh;
TaskHandle_t autocalTaskh;
TaskHandle_t KNMItaskh;
TaskHandle_t udpTaskh;
TaskHandle_t clockTaskh;
TaskHandle_t httpTaskh;
TaskHandle_t PWMTaskh;

void sensirionTask(void *pvParameter);

uint32_t upTime, upTimeHrs;
int resetReason;

uint32_t timeStamp = 1;

extern "C" {
void esp_task_wdt_isr_user_handler(void) { esp_restart(); }

#ifndef NODISPLAY
#define MAXBL 99
#define MINBL 12

#define SDA_PIN GPIO_NUM_45 //  SCD30 
#define SCL_PIN GPIO_NUM_46 // 
#define TEMPSENSOROUT	GPIO_NUM_46 // 
#define ANALOGOUT	GPIO_NUM_46 // 


void setBacklight(int value) { // 5-100
	float perc = MINBL + (value - 5) * (MAXBL / 100.0);
	ESP_LOGI(TAG, "BL %f", perc);
	bsp_display_set_brightness((int)perc);
}
#endif
}

extern "C" void app_main(void) {
	esp_err_t err;
	int presc = 1;
	int waitsForTime = 7;
	int minuteCntr = 0;
	char str[60];
	char str2[25];
	time_t now = 0;
	struct tm timeinfo;
	int lastSecond = -1;

	uint32_t lastLVGLcheckCntr = 0;
	int LVGLtimeOut = LVGLTIMEOUT;
	resetReason = (int)esp_reset_reason();

	i2c_master_bus_init(SDA_PIN, SCL_PIN, I2C_NUM_1); // second port for SCD30 

	// gpio_set_direction (RS485DE_PIN,
	//                     GPIO_MODE_OUTPUT); // outputs to optocoupler
	// gpio_set_direction (RS485TX_PIN, GPIO_MODE_OUTPUT);
	// gpio_set_level (RS485DE_PIN, 1);

	displayMssg_t displayMssg;
	displayMssg.displayItem = DISPLAY_ITEM_MEASLINE;
	displayMssg.str1 = str;
	displayMssg.str2 = str2;

	ESP_LOGI(TAG, "main started");

	err = nvs_flash_init();
	if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
		ESP_ERROR_CHECK(nvs_flash_erase());
		err = nvs_flash_init();
		ESP_LOGI(TAG, "nvs flash erased");
	}
	ESP_ERROR_CHECK(err);

	err = init_spiffs();
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "Failed to initialize SPIFFS (%s)", esp_err_to_name(err));
		return;
	}

	ESP_ERROR_CHECK(esp_event_loop_create_default());

	err = loadSettings();

	httpsReqMssgBox = xQueueCreate(1, sizeof(httpsMssg_t));
	httpsReqRdyMssgBox = xQueueCreate(1, sizeof(httpsMssg_t));

	// #warning "fixed SSID"
	//  strcpy( wifiSettings.SSID , ( char *) "Klepnet2");
	//  strcpy( wifiSettings.pwd , ( char *) "Yellowstone1999");

	// strcpy( wifiSettings.SSID , ( char *) "Steinmeier");
	// strcpy( wifiSettings.pwd , ( char *) "Welkom12.34!");
	// saveSettings();

	// strcpy( wifiSettings.firmwareVersion , ( char *) "12.34!");
	// #warning "wifiSettings.firmwareVersion"

	wifiConnect();

	xTaskCreate(clockTask, "clock", 3 * 1024, NULL, 0,
				&clockTaskh); // wait 5 seconds for time

#ifndef NODISPLAY

	i2c_master_bus_handle_t i2c_bus_handle = bsp_i2c_init();
	initLCDandTouch(i2c_bus_handle);

	//bsp_display_lock(0);
	//lv_demo_widgets();

	
	bsp_display_lock(0);


    // /* Create a label using a built-in Montserrat font */
    // lv_obj_t * title = lv_label_create(lv_scr_act());
    // lv_label_set_text(title, "LVGL ");
    // lv_obj_set_style_text_font(title, &lv_font_montserrat_48, LV_PART_MAIN);
    // lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);

    // /* Add a built-in FontAwesome symbol + text on a second label */
    // lv_obj_t * status = lv_label_create(lv_scr_act());
    // lv_label_set_text(status, LV_SYMBOL_OK " Ready");
    // lv_obj_set_style_text_font(status, &lv_font_montserrat_20, LV_PART_MAIN);
    // lv_obj_align(status, LV_ALIGN_CENTER, 0, 10);

    // /* Reuse a style across multiple objects */
    // static lv_style_t note_style;
    // lv_style_init(&note_style);
    // lv_style_set_text_font(&note_style, &lv_font_montserrat_14);

    // lv_obj_t * note = lv_label_create(lv_scr_act());
    // lv_label_set_text(note, "Enable LV_FONT_MONTSERRAT_* in lv_conf.h");
    // lv_obj_add_style(note, &note_style, LV_PART_MAIN);
    // lv_obj_align(note, LV_ALIGN_BOTTOM_MID, 0, -20);


	xTaskCreatePinnedToCore(guiTask, "guiTask", 4 * 1024, NULL, 2, &guiTaskh, 1);
	vTaskDelay(100);
	setBacklight(userSettings.backLight);
	bsp_display_unlock();

#endif

	xTaskCreate(sensirionTask, "sensirionTask", 3 * 1024, NULL, 0, &SensirionTaskh);
	xTaskCreate(autoCalTask, "autoCalTask", 3 * 1024, NULL, 0, &autocalTaskh);
	xTaskCreate(updTransmitTask, "udptx", 3 * 1024, NULL, 0, &udpTaskh);
	xTaskCreate(KNMItask, "KMNItask", 3 * 1024, NULL, 0, &KNMItaskh);
	xTaskCreate(PWMTask, "PWMTask", 2 * 1024, NULL, 0, &PWMTaskh);

	while (1) {
		vTaskDelay(200 / portTICK_PERIOD_MS);
		rssi = getRssi();
		time(&now);
		localtime_r(&now, &timeinfo);
		if (lastSecond != timeinfo.tm_sec) {
			lastSecond = timeinfo.tm_sec; // every second
			timeStamp++;
			if (timeStamp == 0)
				timeStamp++;
			upTime++;
			upTimeHrs = upTime / 3600;
			if (LVGLcheckCntr != lastLVGLcheckCntr) {
				lastLVGLcheckCntr = LVGLcheckCntr;
				LVGLtimeOut = LVGLTIMEOUT;
			} else {
				if (LVGLtimeOut > 0)
					LVGLtimeOut--;
				else {
					esp_restart();
				}
			}
			//	ESP_LOGI(TAG,"LVGLcheckCntr: %u" , LVGLcheckCntr);
		}

		if (settingsChanged) {
			minuteCntr = 60;
#ifndef NODISPLAY
			setBacklight(userSettings.backLight);
#endif

			settingsChanged = false;
		}
		if (minuteCntr) {
			minuteCntr--;
			if (minuteCntr == 0)
				saveSettings(); // save setttings after delay
		}

		displayMssg.displayItem = DISPLAY_ITEM_STATUSLINE;
		switch (connectStatus) {
		case CONNECT_READY:
		case CONNECTED:
		case CHECKFIRMWARE:
			str[0] = 0; // clear statusline
			break;

		case WPS_ACTIVE:
			//	toggle = !toggle;
			//	if (toggle)
			sprintf(str, "Geen wifi, Druk WPS op modem");
			//	else
			//		sprintf(str, "Druk WPS op modem");
			break;

		default:
			//	snprintf(str, 20, "%s", wifiSettings.SSID);
			snprintf(str, (volatile size_t){sizeof(str)}, "Verbinden met %s", wifiSettings.SSID);
			break;
		}
		if (displayMssgBox)
			xQueueSend(displayMssgBox, &displayMssg, DISPLAYPROCESTTIME);
#ifdef PRINTSTACK
		if (presc-- <= 0) {
			presc = 20;
			minHeapSize = xPortGetMinimumEverFreeHeapSize();

			ESP_LOGI(TAG, "freeHeapSize %d  minEver: %d", xPortGetFreeHeapSize(), minHeapSize);

			// ESP_LOGI(TAG, "wm guiTaskh %d",
			// uxTaskGetStackHighWaterMark(guiTaskh)); ESP_LOGI(TAG, "wm clockT
			// %d", uxTaskGetStackHighWaterMark(clockTaskh)); ESP_LOGI(TAG, "wm
			// SensirionTaskh %d",
			// uxTaskGetStackHighWaterMark(SensirionTaskh)); ESP_LOGI(TAG, "wm
			// autocalTaskh %d", uxTaskGetStackHighWaterMark(autocalTaskh));
			// ESP_LOGI(TAG, "wm udpTaskh %d",
			// uxTaskGetStackHighWaterMark(udpTaskh)); ESP_LOGI(TAG, "wm
			// KNMItaskh %d", uxTaskGetStackHighWaterMark(KNMItaskh));
			// ESP_LOGI(TAG, "wm connectTaskh %d",
			// uxTaskGetStackHighWaterMark(connectTaskh)); ESP_LOGI(TAG, "wm
			// udpServerTaskh %d",
			// uxTaskGetStackHighWaterMark(udpServerTaskh)); if (httpTaskh !=
			// NULL) { 	ESP_LOGI(TAG, "wm httpTaskh %d",
			// uxTaskGetStackHighWaterMark(httpTaskh));
			// }

			// #ifdef USE_OTA
			// 			if (updateTaskh != NULL) {
			// 				ESP_LOGI(TAG, "wm updateTaskh %d",
			// uxTaskGetStackHighWaterMark(updateTaskh));
			// if (updateFWTaskh != NULL)
			// ESP_LOGI(TAG, "wm updateFWTaskh %d",
			// uxTaskGetStackHighWaterMark(updateFWTaskh));

			// 				if (updateSPIFFSTaskh != NULL)
			// 					ESP_LOGI(TAG, "wm
			// updateSPIFFSTaskh %d",
			// uxTaskGetStackHighWaterMark(updateSPIFFSTaskh));
			// 			}
			// #endif
		}
#endif

		// printf("freeHeapSize MALLOC_CAP_DMA:\n");
		// heap_caps_print_heap_info(MALLOC_CAP_DMA);
		// vTaskDelay(1000);
	}
}
