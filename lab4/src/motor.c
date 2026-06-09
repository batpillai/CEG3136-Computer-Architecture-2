// Motor controller app
#include <stdbool.h>
#include <math.h>
#include <stdio.h>

#include "motor.h"
#include "display.h"
#include "touchpad.h"
#include "gpio.h"
#include "timer.h"
#include "adc.h"
#include "sysclk.h"

// GPIO pins
static const Pin_t AI1  = { GPIOB, 10 }; // Motor driver
static const Pin_t AI2  = { GPIOB, 11 }; // Motor driver
static const Pin_t STBY = { GPIOE, 15 }; // Motor driver
static const Pin_t EncA = { GPIOB, 0  }; // Rotary encoder A
static const Pin_t EncB = { GPIOB, 1  }; // Rotary encoder B

// Analog-to-digital converter for potentiometer
static const ADCInput_t Pot = { ADC1, 1, { GPIOC, 0 } }; // ADC1 Ch1 <- PC0

// Timer channel for PWM output
static const TimerIO_t Motor = { TIM1, 1, { GPIOE, 9 }, 0x1 }; // TIM1_CH1, AF1

// Timer period
#define PWM_PSC (100 - 1)  // Prescaler
#define PWM_ARR (240 - 1)  // Auto-reload
#define PWM_RCR ( 50 - 1)  // Repetition count

#define MAX_SPEED 350.0f

static enum { CW = 0, CCW = 1 } direction = CCW;
static enum { OL = 0, CL = 1, CLT = 2 } loopMode = OL;

static float rpmScalingFactor;
static float desiredRPM   = 0.0f;
static float errorRpm     = 0.0f;
static float error        = 0.0f;
static float errorRpmSum  = 0.0f;
static float errorSum     = 0.0f;

// PI controller parameters
int   Np = 4;
float dp = 0.1f;
int   Ni = 70;
float di = 0.001f;

uint32_t pulsesA        = 0;
uint32_t pulsesB        = 0;
uint32_t timerCount     = 0;
uint32_t totalPulses    = 0;
uint32_t prevTimerCount = 0;

// Interrupt callback functions
static void CallbackMotor(void);
static void CallbackEncA(void);
static void CallbackEncB(void);

// Change motor direction
void MotorDirection(int dir) {
    if (dir == CW) {
        GPIO_Output(AI1, HIGH);
        GPIO_Output(AI2, LOW);
        GPIO_Output(STBY, HIGH);
    } else {
        GPIO_Output(AI1, LOW);
        GPIO_Output(AI2, HIGH);
        GPIO_Output(STBY, HIGH);
    }
}

// Initialize app
void Init_Motor(void) {
#if (__FPU_PRESENT == 1) && (__FPU_USED == 1)
    SCB->CPACR |= ((3UL << (10 * 2)) | (3UL << (11 * 2)));
#endif

    ADC_Enable(Pot);

    // Motor output pins
    GPIO_Enable(AI1);
    GPIO_Enable(AI2);
    GPIO_Enable(STBY);
    GPIO_Mode(AI1,  OUTPUT);
    GPIO_Mode(AI2,  OUTPUT);
    GPIO_Mode(STBY, OUTPUT);

    GPIO_Output(AI1, LOW);
    GPIO_Output(AI2, LOW);
    GPIO_Output(STBY, HIGH);

    // Encoder inputs
    GPIO_Enable(EncA);
    GPIO_Enable(EncB);
    GPIO_Mode(EncA, INPUT);
    GPIO_Mode(EncB, INPUT);
    GPIO_Callback(EncA, CallbackEncA, RISE);
    GPIO_Callback(EncB, CallbackEncB, RISE);

    // Timer for PWM
    TimerEnable(Motor);
    TimerPeriod(Motor, PWM_PSC, PWM_ARR, PWM_RCR);
    TimerMode(Motor, OUTCMP, PWM1);
    TimerCallback(Motor, CallbackMotor, UP);
    TimerStart(Motor, OUTCMP);

    MotorDirection(direction);

    // From lab manual calibration
    rpmScalingFactor = 3.20855614973f;
}

// Execute app
void Task_Motor(void) {
    float motorDrivePercentage = (float)ADC_Read(Pot) / 4096.0f;
    desiredRPM = motorDrivePercentage * MAX_SPEED;

    if (timerCount - prevTimerCount > 0) {
        float measuredRPM = (float)totalPulses * rpmScalingFactor;

        if (loopMode == OL) {
            // Open loop: drive directly from pot
            uint16_t ccr = (uint16_t)(motorDrivePercentage * (float)(PWM_ARR + 1));
            TimerOutput(Motor, ccr);

            DisplayPrint(MOTOR, 0, " OL %3d %%", (int)(motorDrivePercentage * 100.0f));
            DisplayPrint(MOTOR, 1, "%cCW %3d RPM",
                         (direction == CCW ? 'C' : ' '),
                         (int)measuredRPM);
        } else {
            // Closed loop
            float Kp = (float)Np * dp;
            float Ki = (float)Ni * di;

            errorRpm     = desiredRPM - measuredRPM;
            errorRpmSum += errorRpm;

            error    = errorRpm    / MAX_SPEED * (float)(PWM_ARR + 1);
            errorSum = errorRpmSum / MAX_SPEED * (float)(PWM_ARR + 1);

            float drive = Kp * error + Ki * errorSum;
            if (drive < 0.0f) drive = 0.0f;
            if (drive > (float)(PWM_ARR + 1)) drive = (float)(PWM_ARR + 1);

            TimerOutput(Motor, (uint16_t)lroundf(drive));

            if (loopMode == CLT) {
                // Tuning mode: show Kp / Ki
                int Kp10   = (int)lroundf(Kp * 10.0f);
                int Kp_int = Kp10 / 10;
                int Kp_dec = abs(Kp10 % 10);

                int Ki1000  = (int)lroundf(Ki * 1000.0f);
                int Ki_int  = Ki1000 / 1000;
                int Ki_dec3 = abs(Ki1000 % 1000);

                DisplayPrint(MOTOR, 0, "Kp:%d.%1d   %3d RPM",
                             Kp_int, Kp_dec, (int)desiredRPM);
                DisplayPrint(MOTOR, 1, "Ki:%d.%03d %3d RPM",
                             Ki_int, Ki_dec3, (int)measuredRPM);
            } else {
                DisplayPrint(MOTOR, 0, "CL   %3d RPM", (int)desiredRPM);
                DisplayPrint(MOTOR, 1, "%s  %3d RPM",
                             (direction == CW) ? "CW " : "CCW",
                             (int)measuredRPM);
            }
        }

        totalPulses    = 0;
        prevTimerCount = timerCount;
    }

    // Touchpad controls
    switch (TouchInput(MOTOR)) {
        case N0:
            if (loopMode == CLT) {
                Np = 0;
                Ni = 0;
            }
            break;
        case N1:
            direction = CW;
            MotorDirection(direction);
            errorRpmSum = 0;
            errorSum    = 0;
            break;
        case N2:
            if (loopMode == CLT) Np++;
            break;
        case N3:
            if (loopMode == CLT) Ni++;
            break;
        case N4:
            direction = CCW;
            MotorDirection(direction);
            errorRpmSum = 0;
            errorSum    = 0;
            break;
        case N5:
            if (loopMode == CLT && Np >= 1) Np--;
            break;
        case N6:
            if (loopMode == CLT && Ni >= 1) Ni--;
            break;
        case N7:
            loopMode     = OL;
            errorRpmSum  = 0;
            errorSum     = 0;
            break;
        case N8:
            loopMode     = CL;
            errorRpmSum  = 0;
            errorSum     = 0;
            break;
        case N9:
            loopMode     = CLT;
            errorRpmSum  = 0;
            errorSum     = 0;
            break;
        default:
            break;
    }
}

// Timer 1 update
void CallbackMotor(void) {
    timerCount++;
    totalPulses = pulsesA + pulsesB;
    pulsesA = 0;
    pulsesB = 0;
}

// Rotary encoder A rising edge
void CallbackEncA(void) {
    pulsesA++;
}

// Rotary encoder B rising edge
void CallbackEncB(void) {
    pulsesB++;
}
