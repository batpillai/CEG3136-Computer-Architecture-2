// Alarm system app
#include <stdio.h>
#include "alarm.h"
#include "systick.h"
#include "gpio.h"

// GPIO pins
static const Pin_t Button   = {GPIOB, 2};   // E-stop
static const Pin_t Sensor   = {GPIOB, 9};   // Motion sensor
static const Pin_t Alarm    = {GPIOA, 0};   // Buzzer
static const Pin_t BlueLED  = {GPIOB, 7};
static const Pin_t GreenLED = {GPIOC, 7};
static const Pin_t RedLED   = {GPIOA, 9};

// States
static enum { DISARMED, ARMED, TRIGGERED } state;

// Constants
#define BLINK_PERIOD     1000   // 1 second blink
#define HOLD_PERIOD      3000   // 3 seconds hold to disarm
#define DEBOUNCE_PERIOD  50     // 50 ms debounce

// Variables
static int holdStartTime = 0;
static int lastDebounceTime = 0;
static int buttonHeld = 0;
static int lastButtonState = 0;

// Motion sensor interrupt
static void CallbackMotionDetect(void) {
	if (state == ARMED) {
		state = TRIGGERED;
		printf("MOTION DETECTED → ALARM TRIGGERED\n");
	}
}

// Initialization code
void Init_Alarm(void) {
	GPIO_Enable(Button);
	GPIO_Mode(Button, INPUT);

	GPIO_Enable(Sensor);
	GPIO_Mode(Sensor, INPUT);

	GPIO_Enable(Alarm);
	GPIO_Mode(Alarm, OUTPUT);
	GPIO_Output(Alarm, LOW);

	GPIO_Enable(BlueLED);
	GPIO_Mode(BlueLED, OUTPUT);
	GPIO_Output(BlueLED, LOW);

	GPIO_Enable(GreenLED);
	GPIO_Mode(GreenLED, OUTPUT);
	GPIO_Output(GreenLED, LOW);

	GPIO_Enable(RedLED);
	GPIO_Mode(RedLED, OUTPUT);
	GPIO_Output(RedLED, LOW);

	GPIO_Callback(Sensor, CallbackMotionDetect, RISE);

	state = ARMED;
	printf("System initialized → ARMED\n");
}

// Handle E-stop button logic
void HandleButton(void) {
	int now = TimeNow();
	int buttonState = GPIO_Input(Button);

	// Debounce check
	if (TimePassed(lastDebounceTime) < DEBOUNCE_PERIOD)
		return;

	// Button pressed
	if (buttonState == HIGH && lastButtonState == LOW) {
		holdStartTime = now;
		buttonHeld = 1;
		lastDebounceTime = now;
	}

	// While button held
	if (buttonState == HIGH && buttonHeld) {
		if (TimePassed(holdStartTime) >= HOLD_PERIOD) {
			// Hold 3s → DISARM system completely
			if (state != DISARMED) {
				state = DISARMED;
				printf("Button held 3s → SYSTEM DISARMED\n");

				// Turn off everything
				GPIO_Output(Alarm, LOW);
				GPIO_Output(BlueLED, LOW);
				GPIO_Output(GreenLED, LOW);
				GPIO_Output(RedLED, LOW);
			}
			buttonHeld = 0;
		}
	}

	// Button released
	if (buttonState == LOW && lastButtonState == HIGH) {
		lastDebounceTime = now;

		// Short press (<3s)
		if (TimePassed(holdStartTime) < HOLD_PERIOD) {
			// From TRIGGERED or DISARMED → re-arm
			if (state == TRIGGERED || state == DISARMED) {
				printf("Short press → SILENCE + RE-ARM\n");
				GPIO_Output(Alarm, LOW);
				GPIO_Output(RedLED, LOW);
				state = ARMED;  // ✅ Sensor re-armed instantly
			}
		}

		buttonHeld = 0;
	}

	lastButtonState = buttonState;
}

// Main task loop
void Task_Alarm(void) {
	HandleButton();

	switch (state) {
		case DISARMED:
			printf("STATE: DISARMED\n");
			GPIO_Output(Alarm, LOW);
			GPIO_Output(BlueLED, LOW);
			GPIO_Output(GreenLED, LOW);
			GPIO_Output(RedLED, LOW);
			msDelay(200);
			break;

		case ARMED:
			printf("STATE: ARMED\n");
			GPIO_Output(RedLED, LOW);
			GPIO_Output(Alarm, LOW);

			// Alternate LEDs
			GPIO_Output(BlueLED, HIGH);
			GPIO_Output(GreenLED, LOW);
			msDelay(BLINK_PERIOD / 2);
			GPIO_Output(BlueLED, LOW);
			GPIO_Output(GreenLED, HIGH);
			msDelay(BLINK_PERIOD / 2);
			break;

		case TRIGGERED:
			printf("STATE: TRIGGERED\n");
			GPIO_Output(BlueLED, LOW);
			GPIO_Output(GreenLED, LOW);

			GPIO_Toggle(RedLED);
			GPIO_Toggle(Alarm);
			msDelay(BLINK_PERIOD);
			break;
	}
}
