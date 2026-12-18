/*
 * updateTask.h
 *
 *  Created on: Jan 8, 2024
 *      Author: dig
 */

#ifndef COMPONENTS_OTA_INCLUDE_UPDATETASK_H_
#define COMPONENTS_OTA_INCLUDE_UPDATETASK_H_


#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"

#define BINARY_INFO_FILENAME "firmWareVersion.txt"
#define SPIFFS_INFO_FILENAME "storageVersion.txt"

#define BUFFSIZE 		1024 // buffer size for http

esp_err_t getNewVersion (char * infoFileName , char * newVersion);
void updateTask(void *pvParameter);
extern volatile bool forceUpdate;
extern volatile bool updateTaskHasFinished;
extern volatile bool updateTaskError;


extern TaskHandle_t updateFWTaskh;
extern TaskHandle_t updateSPIFFSTaskh;


typedef enum {UPDATE_RDY, UPDATE_BUSY, UPDATE_ERROR } updateStatus_t;
extern volatile updateStatus_t updateStatus;

#endif /* COMPONENTS_OTA_INCLUDE_UPDATETASK_H_ */
