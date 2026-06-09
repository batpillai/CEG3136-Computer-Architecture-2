#include <stdio.h>
#include "gpio.h"
#include "systick.h"

int main(void){
	//Initialize apps
	Init_Alarm();

	StartSysTick();

	while(1){
		//Run apps
		Task_Alarm();

		WaitForSysTick();
	}
}
