/*
 * sensirionTask.cpp
 *
 *  Created on: Jan 5, 2022
 *      Author: dig
 */

#define LOG_LOCAL_LEVEL ESP_LOG_NONE
// #define LOG_LOCAL_LEVEL ESP_LOG_ERROR

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "CGIcommonScripts.h"
#include "ClockDisplay.h"
#include "PID.h"
#include "SCD30.h"
#include "averager.h"
#include "cgiScripts.h"
#include "guiTask.h"
#include "i2c.h"
#include "log.h"
#include "sensirionTask.h"
#include "settings.h"
#include "udpClient.h"
#include "wifiConnect.h"

#include <math.h>
#include <string.h>

#define MAXRETRIES 5
#define UDPTXPORT 5050
#define OLDUDPTXPORT 5001
#define SCD30_TIMEOUT 2500 // * 10ms
#define CO2AUTOCALTIME 15  // minutes

#define NR_SENSORVALUES 3

// #define SIMULATE

static const char *TAG = "sensirionTask";

extern int scriptState;
extern int moduleNr;

#define MAXLOGVALUES (24 * 60)

static log_t lastVal;
bool calvaluesReceived;
static log_t avgVal; // avgeraged values
bool sensirionError;
static int timeOuts;
static int retriestotal;
static int resets;

extern uint32_t timeStamp;
static SCD30 airSensor;

Averager co2Averager;
Averager tempAverager;
Averager humAverager;
extern int rssi;

float getTemperature(void) { return lastVal.temperature; }
const char *getFirmWareVersion();
void setPWM(int perc);

void testLog(void) {
	int logTxIdx = 0;
	for (int p = 0; p < 20; p++) {
		tLog[logTxIdx].timeStamp = timeStamp++;
		tLog[logTxIdx].temperature = 10 + (float)p / 10.0;
		tLog[logTxIdx].hum = 20 + (float)p / 3.0;
		tLog[logTxIdx].co2 = 200 + p;
		logTxIdx++;
		if (logTxIdx >= MAXLOGVALUES)
			logTxIdx = 0;
	}
}
esp_err_t initSCD30(void) {
	int retries = 0;

	retries = MAXRETRIES;
	esp_err_t err;

	vTaskDelay(2000 / portTICK_PERIOD_MS); // boot up time = 2 seconds

	do {
		err = airSensor.setMeasurementInterval(MEASINTERVAL);
		retriestotal++;
	} while (err != ESP_OK && (retries-- > 0));
	vTaskDelay(100 / portTICK_PERIOD_MS); // wait for SCD30 to be ready
	if (err == ESP_OK) {
		retries = MAXRETRIES;
		do {
			err = airSensor.setAutoSelfCalibration(false); // disable ASC
			retriestotal++;
		} while (err != ESP_OK && (retries-- > 0));
	}

	if (err == ESP_OK) {
		retries = MAXRETRIES;
		do {
			err = airSensor.beginMeasuring(0);
			retriestotal++;
		} while (err != ESP_OK && (retries-- > 0));
	}
	ESP_LOGI(TAG, "retriestotal: %d", retriestotal);
	if (err == ESP_OK)
		ESP_LOGI(TAG, "initialized");
	else
		ESP_LOGE(TAG, "Error initializing!");
	return err;
}

// sends averaged values at  11,21,31 for module 1  12, 22 for module 2 etc
void updTransmitTask(void *pvParameter) {

	time_t now;
	struct tm timeinfo;
	char str[80];
	bool isSend = false;

	while (connectStatus != CONNECT_READY) {
		vTaskDelay(100);
	}

	vTaskDelay(5000 / portTICK_PERIOD_MS); // wait to start for samples to collect

	while (1) {
		vTaskDelay(100 / portTICK_PERIOD_MS);
		time(&now);
		localtime_r(&now, &timeinfo);
		if ((timeinfo.tm_sec % 10) == moduleNr) {
			if (!isSend) {
				isSend = true;
				sprintf(str, "S3,%2.0f,%2.2f,%3.1f,%d,%lu\n\r", avgVal.co2, avgVal.temperature - userSettings.temperatureOffset,
						avgVal.hum - userSettings.RHoffset, getRssi(), (unsigned long)timeStamp);
				UDPsendMssg(UDPTXPORT, str, strlen(str));
				//	ESP_LOGI(TAG, "UDP send %s %d", str, timeinfo.tm_sec);
			}
		} else
			isSend = false;
	}
}

void sensirionTask(void *pvParameter) {
	displayMssg_t displayMssg;
	char displayStr[NR_SENSORVALUES][80];
	int dummy;
	time_t now = 0;
	struct tm timeinfo;
	int lastminute = -1;
	int co2autoCalTimer = CO2AUTOCALTIME;
	int sensirionTimeoutTimer = 20;
	int skipFirstReadings = 2;

	displayMssg.displayItem = DISPLAY_ITEM_MEASLINE;
	displayMssg.str2 = NULL;
	ESP_LOGI(TAG, "Starting SCD30 task");

	log_t *measLog = initLog();
	if (measLog == NULL) {
		ESP_LOGE(TAG, "No memory for log!");
	}

	i2c_master_bus_handle_t I2CbusHandle = getI2CbusHandle(); // second port
	gpio_set_pull_mode((gpio_num_t)SDA_PIN, GPIO_PULLUP_ONLY);
	gpio_set_pull_mode((gpio_num_t)SCL_PIN, GPIO_PULLUP_ONLY);

	co2Averager.setAverages(AVERAGES);
	tempAverager.setAverages(AVERAGES);
	humAverager.setAverages(AVERAGES);

	while (airSensor.begin(I2CbusHandle, false, true) != ESP_OK) {
		ESP_LOGE(TAG, "Air sensor not detected");
		if (sensirionTimeoutTimer > 0)
			sensirionTimeoutTimer--;
		else
			sensirionError = true;
		vTaskDelay(2000 / portTICK_PERIOD_MS);
	}

	if (airSensor.setMeasurementInterval(20) != ESP_OK)
		ESP_LOGE(TAG, "Error setMeasurementInterval");

	sensirionError = false;
	sensirionTimeoutTimer = SCD30_TIMEOUT;

	vTaskDelay(2000 / portTICK_PERIOD_MS); // reject first samples

	xTaskCreate(updTransmitTask, "udptx", 4 * 1024, NULL, 0, NULL);
	// testLog();
	while (1) {
		vTaskDelay(2 / portTICK_PERIOD_MS);

		time(&now);
		localtime_r(&now, &timeinfo);

		if (sensirionError)
			sensirionTimeoutTimer = 0; //
		if (sensirionTimeoutTimer-- == 0) {
			ESP_LOGE(TAG, "Air sensor timeout");
			resets++;
			airSensor.reset();
			if (initSCD30() != ESP_OK)
				sensirionError = true;
			else {
				sensirionError = false;
				sensirionTimeoutTimer = SCD30_TIMEOUT;

				if (airSensor.begin(I2CbusHandle, false, false) != ESP_OK) {
					ESP_LOGE(TAG, "Air sensor begin failed");
					sensirionError = true;
				} else
					ESP_LOGI(TAG, "Air sensor begin ok");
			}
		}

		if (!sensirionError && (airSensor.readMeasurement() == ESP_OK)) {
			sensirionTimeoutTimer = SCD30_TIMEOUT;
			lastVal.co2 = airSensor.getCO2();
			lastVal.temperature = airSensor.getTemperature(); //- userSettings.temperatureOffset;
			lastVal.hum = airSensor.getHumidity();			  //-userSettings.CO2offset;
			if (skipFirstReadings == 0) {					  // firstReadings Co2 often wrong
				if (lastVal.co2 > 350) {					  // first measurement invalid, reject
					co2Averager.write(lastVal.co2 * 1000.0);
					tempAverager.write(lastVal.temperature * 1000.0);
				//	humAverager.write(lastVal.hum * 1000.0);
					humAverager.write(PIDsetting * 1000.0);  // todo 
				}
			} else {
				skipFirstReadings--;
				lastVal.co2 = 9999;
			}
		//	updatePID(lastVal.temperature - userSettings.temperatureOffset);
			for (int n = 0; n < NR_SENSORVALUES; n++) {
				displayMssg.line = n;
				displayMssg.str1 = displayStr[n];
				switch (n) {
				case 0:
					sprintf(displayStr[n], "%2.1f", lastVal.temperature - userSettings.temperatureOffset);
					ESP_LOGI(TAG, "t %f  o %f", lastVal.temperature, userSettings.temperatureOffset);
					break;
				case 1:
					sprintf(displayStr[n], "%2.1f", lastVal.hum - userSettings.RHoffset);
					break;
				case 2:
					ESP_LOGI(TAG, "CO2 value: %f ", lastVal.co2);
					if ((lastVal.co2 >= 9999) || (lastVal.co2 < 350)) // error sensor
						sprintf(displayStr[n], "----");
					else
						sprintf(displayStr[n], "%2.0f", lastVal.co2);
					break;
				}
				if (displayMssgBox != NULL) {
					if (xQueueSend(displayMssgBox, &displayMssg, DISPLAYPROCESTTIME) != pdPASS)
						ESP_LOGE(TAG, "displayto");
				}
			}
		}

		if (sensirionError) {
			ESP_LOGE(TAG, "Error");
			for (int n = 0; n < NR_SENSORVALUES; n++) {
				displayMssg.line = n;
				displayMssg.str1 = displayStr[n];
				sprintf(displayStr[n], "----");
				if (xQueueSend(displayMssgBox, &displayMssg, DISPLAYPROCESTTIME) != pdPASS)
					ESP_LOGE(TAG, "display to 2");
			}
			avgVal.co2 = 9999; // errorvalue for WTW
			co2Averager.clear();
			tempAverager.clear();
			humAverager.clear();
			vTaskDelay(100 / portTICK_PERIOD_MS);
		} else {
#ifdef TURBO_MODE
			addToLog(avgVal); // add to cyclic log buffer
#else
			if ((co2Averager.getNrValues() >= 2) && (lastminute != timeinfo.tm_min)) {
				avgVal.co2 = co2Averager.average() / 1000.0;
				avgVal.temperature = tempAverager.average() / 1000.0;
				avgVal.hum = humAverager.average() / 1000.0;
				avgVal.timeStamp = timeStamp;
				addToLog(avgVal);			  // add to cyclic log buffer
				
				updatePID(avgVal.temperature - userSettings.temperatureOffset);

				lastminute = timeinfo.tm_min; // every minute
				if (userSettings.isCalibrated && (avgVal.co2 < 400)) {
					if (co2autoCalTimer > 0)
						co2autoCalTimer--;
					else {
						ESP_LOGI(TAG, "CO2 value too low, Calibrate");
						airSensor.setForcedRecalibrationFactor(410);
						co2autoCalTimer = CO2AUTOCALTIME;
						co2Averager.clear();
					}
				} else
					co2autoCalTimer = CO2AUTOCALTIME;
			}
#endif
			if (calvaluesReceived) {
				calvaluesReceived = false;
				if (calValues.CO2 != NOCAL) { // then real CO2 received
					airSensor.setForcedRecalibrationFactor(calValues.CO2);
					if (!userSettings.isCalibrated) {
						userSettings.isCalibrated = true;
						saveSettings();
					}
					calValues.CO2 = NOCAL;
				}
			}
		}
	}
} // end sensirionTask

void getAvgMeasValues(sensorMssg_t *dest) {
	dest->co2 = avgVal.co2;
	dest->hum = avgVal.hum;
	dest->temperature = avgVal.temperature;
}

// CGI stuff

int printLog(log_t *logToPrint, char *pBuffer) {
	int len;
	len = sprintf(pBuffer, "%lu,", logToPrint->timeStamp);
	len += sprintf(pBuffer + len, "%3.0f,", logToPrint->co2);
	len += sprintf(pBuffer + len, "%3.2f,", logToPrint->temperature - userSettings.temperatureOffset);
//	len += sprintf(pBuffer + len, "%3.2f\n", logToPrint->hum - userSettings.RHoffset);
	len += sprintf(pBuffer + len, "%3.2f\n", logToPrint->hum); // todo 
	return len;
}

// prints last measurement values
int getRTMeasValuesScript(char *pBuffer, int count) {
	int len = 0;

	switch (scriptState) {
	case 0:
		scriptState++;
		len = printLog(&avgVal, pBuffer);
		return len;
		break;
	default:
		break;
	}
	return 0;
}

int getInfoValuesScript(char *pBuffer, int count) {
	int len = 0;
	switch (scriptState) {
	case 0:
		scriptState++;
		len = sprintf(pBuffer, "%s\n", "Naam,Waarde");
		len += sprintf(pBuffer + len, "%s,%s\n", "Naam", userSettings.moduleName);
		len += sprintf(pBuffer + len, "%s,%3.0f\n", "CO2", avgVal.co2);
		len += sprintf(pBuffer + len, "%s,%3.2f\n", "Temperatuur", avgVal.temperature - userSettings.temperatureOffset);
		len += sprintf(pBuffer + len, "%s,%3.1f\n", "Vochtigheid", avgVal.hum - userSettings.RHoffset);
		return len;
	case 1:
		scriptState++;
		len = sprintf(pBuffer, "%s,%1.1f\n", "Temperatuur offset", userSettings.temperatureOffset);
		len += sprintf(pBuffer + len, "%s,%1.1f\n", "RH offset", userSettings.RHoffset);
		len += sprintf(pBuffer + len, "%s,%1.1f\n", "PID", PIDsetting);
		len += sprintf(pBuffer + len, "%s,%1.2f\n", "PIDdiff", PIDdiff);
		len += sprintf(pBuffer + len, "%s,%d\n", "RSSI", rssi);
#ifdef USE_OTA
		len += sprintf(pBuffer + len, "%s,%s\n", "Firmwareversie", wifiSettings.firmwareVersion);
		len += sprintf(pBuffer + len, "%s,%s\n", "SPIFFS versie", wifiSettings.SPIFFSversion);
#endif
		return len;
		break;
	case 2:
		scriptState++;
		// len = sprintf(pBuffer, "%s,%d\n", "timeouts", timeOuts);
		// len += sprintf(pBuffer + len, "%s,%d\n", "retriestotal", retriestotal);
		// len += sprintf(pBuffer + len, "%s,%d\n", "Sensor resets", resets);
		len += sprintf(pBuffer + len, "%s,%lu\n", "Secondeteller", (unsigned long)timeStamp);
		return len;
		break;

	default:
		break;
	}
	return 0;
}

// only build javascript table

int getCalValuesScript(char *pBuffer, int count) {
	int len = 0;
	switch (scriptState) {
	case 0:
		scriptState++;
		len = sprintf(pBuffer, "%s\n", "Meting,Referentie,Stel in");
		len += sprintf(pBuffer + len, "%s\n", "CO2\n temperatuur\n RH");
		return len;
		break;
	default:
		break;
	}
	return 0;
}

int getSensorNameScript(char *pBuffer, int count) {
	int len = 0;
	switch (scriptState) {
	case 0:
		scriptState++;
		//	len = sprintf(pBuffer, "Actueel,Nieuw\n");
		//	len = sprintf(pBuffer, "Sensor naam\n");
		len = sprintf(pBuffer, "%s\n", userSettings.moduleName);
		return len;
		break;
	default:
		break;
	}
	return 0;
}

// int saveSettingsScript(char *pBuffer, int count) {
// 	saveSettings();
// 	return 0;
// }

// int cancelSettingsScript(char *pBuffer, int count) {
// 	loadSettings();
// 	return 0;
// }

calValues_t calValues = {NOCAL, NOCAL, NOCAL};

const CGIdesc_t calibrateDescriptors[] = {
	{"dummy", NULL, FLT, 1}, // ??
	{"temperatuur", &calValues.temperature, FLT, 1},
	{"RH", &calValues.hum, FLT, 1},
	{"CO2", &calValues.CO2, FLT, 1},
	{NULL, NULL, INT, 1},
};

void parseCGIWriteData(char *buf, int received) {
	bool save = false;

	if (strncmp(buf, "forgetWifi", 10) == 0) {
		ESP_LOGI(TAG, "Wifisettings erased");
		strcpy(wifiSettings.SSID, "xx");
		strcpy(wifiSettings.pwd, "xx");
		saveSettings();
		esp_restart();
	}
	if (strncmp(buf, "setVal:", 7) == 0) { // values are written , in sensirionTasks write these to SCD30
		if (readActionScript(&buf[7], writeVarDescriptorTable) >= 0) {
			save = true;
		}
		if (readActionScript(&buf[7], advancedWriteVarDescriptorTable) >= 0) {
			save = true;
		}
	}

	if (strncmp(buf, "setCal:", 7) == 0) { // calvalues are written , in sensirionTasks write these to SCD30
		if (readActionScript(&buf[7], calibrateDescriptors)) {
			calvaluesReceived = true; // update CO2 synchronous above

			ESP_LOGI(TAG, "calvalues received: %f, %f, %f", calValues.CO2, calValues.temperature, calValues.hum);

			if (calValues.temperature != NOCAL) { // then real temperature received
				userSettings.temperatureOffset = avgVal.temperature - calValues.temperature;
				save = true;
			}
			if (calValues.hum != NOCAL) { // then real temperature received
				userSettings.RHoffset = avgVal.hum - calValues.hum;
				save = true;
			}
		}
	}
	if (save)
		saveSettings();
}
