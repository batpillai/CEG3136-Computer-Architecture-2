// System headers
#include <stdio.h>
#include "display.h"
#include "touchpad.h"

// Device driver headers
#include "systick.h"
#include "i2c.h"
#include "gpio.h"
#include "calc.h"
#include "spi.h"
#include "enviro.h"
#include "motor.h"

// App headers
#include "alarm.h"
#include "game.h"

int main(void) {
    // Initialize apps
    Init_Alarm();
    Init_Game();
    Init_Calc();
    Init_Enviro();
    Init_Motor();

    // Enable system services
    StartSysTick();
    DisplayEnable();

    while (1) {
        // Run apps
        Task_Alarm();
        Task_Game();
        Task_Calc();
        Task_Enviro();
        Task_Motor();

        // Housekeeping
        UpdateIOExpanders();
        UpdateDisplay();
        ScanTouchpad();
        ServiceI2CRequests();
        ServiceSPIRequests();   // <-- critical for Enviro SPI state machine
        WaitForSysTick();
    }
}
