/*
 * TR10.h
 *
 *  Created on: Apr 18, 2022
 *      Author: dig
 */

#ifndef MAIN_INCLUDE_TR10_H_
#define MAIN_INCLUDE_TR10_H_

void PWMoutputInit(void);
void setTR10temperature ( float temperature);
void TR10Task( void * parameters);

typedef enum { TR10_OFF, TR10_ON } tr10Status_t;

extern tr10Status_t tr10Status;

#endif 