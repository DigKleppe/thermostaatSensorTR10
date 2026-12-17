

#ifndef _LCD_H
#define _LCD_H


#define EXAMPLE_DISPLAY_ROTATION LV_DISP_ROT_270 //LV_DISP_ROT_NONE
#define EXAMPLE_LCD_H_RES 320
#define EXAMPLE_LCD_V_RES 480
#define LCD_BUFFER_SIZE EXAMPLE_LCD_H_RES *EXAMPLE_LCD_V_RES

#include "bsp_i2c.h"
#include "bsp_display.h"
#include "bsp_touch.h"
#include "lv_port.h"

extern lv_disp_t *display;

void initLCDandTouch(i2c_master_bus_handle_t i2c_bus_handle);
bool bsp_display_lock(uint32_t timeout_ms);
void bsp_display_unlock(void);


#define BSP_LCD_H_RES EXAMPLE_LCD_V_RES  // gui rotated 
#define BSP_LCD_V_RES EXAMPLE_LCD_H_RES
#define DISP_BUF_SIZE BSP_LCD_H_RES * 20
#endif