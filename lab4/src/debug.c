#include "stm32l5xx.h"

int __io_putchar(int c){
	ITM_SendChar(c);
	return c;
}
