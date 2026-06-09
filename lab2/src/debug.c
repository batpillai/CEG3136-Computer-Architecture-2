/*
 * debug.c
 *
 *  Created on: Sep 25, 2025
 *      Author: lourdesnajjar
 */


#include "../../Lab2/Drivers/CMSIS/Device/ST/STM32L5xx/Include/stm32l5xx.h"

int __io_putchar(int c){
	ITM_SendChar(c);
	return c;
}
