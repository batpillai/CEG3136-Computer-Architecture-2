// System headers
#include <stdio.h>
#include "display.h"

// Device driver headers
#include "systick.h"
#include "i2c.h"
#include "gpio.h"

// App headers
#include "alarm.h"
#include "game.h"

int main (void){
	// Initialize apps
	Init_Alarm();
	Init_Game();

	// Enable system services
	StartSysTick();

	while (1) {
		// Run apps
		Task_Alarm();
		Task_Game();

		// Housekeeping
		UpdateIOExpanders();
		UpdateDisplay();
		ServiceI2CRequests();
		WaitForSysTick();
	}
}








