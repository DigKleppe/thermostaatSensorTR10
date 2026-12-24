
#include "CGIcommonScripts.h"
#include "cgiScripts.h"
#include "esp_netif_ip_addr.h"
#include "sensirionTask.h"
#include "settings.h"
#include "softwareVersions.h"
#include "updateTask.h"
#include "wifiConnect.h"

#include <string.h>

#include "esp_log.h"
const char *TAG = "commonscripts";

#include "esp_log.h"
extern int scriptState;
extern int resetCause;
extern int pingFailedCntr;
// static int rssi;

// const char firmWareVersion[] = FIRMWARE_VERSION;

const CGIdesc_t writeVarDescriptorTable[] = {
	{"Gewenste temperatuur", &userSettings.temperatureSetpoint, FLT, 1},
	{"Automatisch dal", &userSettings.autoOff, BOOL, 1},
	{"Verlaging tijdens hoog tarief °C", &userSettings.lowDelta, FLT, 1},
	{"Verhoging voor hoog tarief °C", &userSettings.preheatDelta, FLT, 1},
	{"Ingangstijd verhoging voor hoog tarief", &userSettings.timePreheatStart, TIMESWITCH, 1},
	{"Ingansgtijd hoog tarief", &userSettings.timeLow, TIMESWITCH, 1},
	{"Ingansgtijd normaal tarief", &userSettings.timeNormal, TIMESWITCH, 1},
	{"Warmtepomp aan", &userSettings.TR10_On, BOOL, 1},
	{NULL, NULL, INT, 1},
};

const CGIdesc_t advancedWriteVarDescriptorTable[] = {
	{"Temperatuuroffset", &userSettings.temperatureOffset, FLT, 1},
	{"RH offset", &userSettings.RHoffset, FLT, 1},
	{"TR10 offset", &userSettings.TR10offset, FLT, 1},
	{"Instelling op TR10", &userSettings.TR10setting, FLT, 1},
	{NULL, NULL, INT, 1},
};

int getCGItable(const CGIdesc_t *descr, char *pBuffer, int count) {
	int len = 0;
	do {
		len += sprintf(pBuffer + len, "%s,", descr->name);
		switch (descr->type) {
		case INT:
			len += sprintf(pBuffer + len, "%d\n", *(int *)descr->pValue);
			break;
		case FLT:
			len += sprintf(pBuffer + len, "%1.1f\n", *(float *)descr->pValue);
			break;
		case STR:
			len += sprintf(pBuffer + len, "%s\n", (char *)descr->pValue);
			break;
		case BOOL:
			if (*(bool *)descr->pValue > 0)
				len += sprintf(pBuffer + len, "1\n");
			else
				len += sprintf(pBuffer + len, "0\n");
			break;

		case TIMESWITCH: {
			timeSwitch_t *ts = (timeSwitch_t *)descr->pValue;
			len += sprintf(pBuffer + len, "%2hhd:%02hhd\n", ts->hr, ts->min);
		} break;

		case IPADDR: {
			esp_ip4_addr_t addr = (esp_ip4_addr_t) * (uint32_t *)descr->pValue;
			len += sprintf(pBuffer + len, IPSTR, IP2STR(&addr));
			len += sprintf(pBuffer + len, "\n");
		} break;

		default:
			break;
		}
		descr++;
	} while (descr->name != NULL);
	return len;
}

int getSettingsScript(char *pBuffer, int count) {
	int len = 0;
	switch (scriptState) {
	case 0:
		scriptState++;
		len = sprintf(pBuffer, "Parameter, Waarde,Stel in\n");
		len += getCGItable(writeVarDescriptorTable, pBuffer + len, count);
		return len;
		break;
	default:
		break;
	}
	return 0;
}

int getAdvSettingsScript(char *pBuffer, int count) {
	int len = 0;
	switch (scriptState) {
	case 0:
		scriptState++;
		len = sprintf(pBuffer, "Parameter, Waarde,Stel in\n");
		len += getCGItable(advancedWriteVarDescriptorTable, pBuffer + len, count);
		return len;
		break;
	default:
		break;
	}
	return 0;
}

// int getCommonInfoScript(char *pBuffer, int count) {
// 	int len = 0;
// 	switch (scriptState) {
// 	case 0:
// 		scriptState++;
// 		len = sprintf(pBuffer, "Parameter, Waarde\n");
// 		rssi = getRssi();
// 		len += getCGItable(commonInfoTable, pBuffer + len, count);
// 		return len;
// 		break;
// 	default:
// 		break;
// 	}
// 	return 0;
// }

int saveSettingsScript(char *pBuffer, int count) {
	saveSettings();
	return 0;
}

int cancelSettingsScript(char *pBuffer, int count) {
	loadSettings();
	return 0;
}

int setUserDefaultsScript(char *pBuffer, int count) {
	setUserDefaults();
	return 0;
}

int setAdvUserDefaultsScript(char *pBuffer, int count) {
	setAdvDefaults();
	return 0;
}

int checkUpdatesScript(char *pBuffer, int count) {
	forceUpdate = true;
	return 0;
}

int forgetWifiScript(char *pBuffer, int count) {
	strcpy(wifiSettings.SSID, ESP_WIFI_SSID); // Asus test router
	strcpy(wifiSettings.pwd, ESP_WIFI_PASS);
	wifiSettings.gw = (esp_ip4_addr_t)0;
	saveSettings();
	esp_restart();
	return 0;
}

// void parseCGIWriteData(char *buf, int received) {
// 	bool save = false;
// 	if (strncmp(buf, "setVal:", 7) == 0) { // values are written , in sensirionTasks write these to SCD30
// 		if (readActionScript(&buf[7], writeVarDescriptorTable) >= 0) {
// 			save = true;
// 		}
// 		if (readActionScript(&buf[7], advancedWriteVarDescriptorTable) >= 0) {
// 			save = true;
// 		}
// 	}
// 	if (save)
// 		saveSettings();
// }
