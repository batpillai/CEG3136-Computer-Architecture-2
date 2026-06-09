/*
 * game.c
 *
 *  Updated: Oct 25, 2025
 *      Author: lourdesnajjar
 */

#include "game.h"
#include "gpio.h"
#include "systick.h"
#include "display.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#define NUM_LEDS       8
#define TITLE_BLINK_MS 200
#define GAME_DURATION  60000   // 1 minute

// Game speeds in ms (spawn period)
static const uint32_t gameSpeeds[] = {1000, 500, 250};
#define NUM_SPEEDS (sizeof(gameSpeeds)/sizeof(gameSpeeds[0]))

// Button mappings
#define BTN_SELECT (1 << 10) // SW3
#define BTN_START  (1 << 11) // SW4

// Game states
typedef enum {
    STATE_TITLE,
    STATE_PLAY,
    STATE_END
} GameState_t;

// Mole structure
typedef struct {
    bool active;
    Time_t spawnTime;
} Mole_t;

// Globals
static GameState_t state;
static uint32_t gameSpeedIdx = 0;
static Mole_t moles[NUM_LEDS];
static Time_t lastSpawn;
static Time_t gameStart;
static int score = 0;

// Debounce helper
static uint16_t prevButtons = 0;

// --------------------------------------------------------

void Init_Game(void) {
    GPIO_PortEnable(GPIOX);
    DisplayEnable();
    DisplayColor(0x0000FF); // Blue for title
    DisplayPrint(0, "Whack-a-Mole!");
    state = STATE_TITLE;
    srand(TimeNow()); // seed RNG
}

// --------------------------------------------------------

void resetMoles(void) {
    for (int i = 0; i < NUM_LEDS; i++)
        moles[i].active = false;
}

// --------------------------------------------------------

static void titleScreen(void) {
    static Time_t lastBlink = 0;
    static uint8_t leds = 0;

    if (TimePassed(lastBlink) >= TITLE_BLINK_MS) {
        leds = rand() & 0xFF; // random LED pattern
        GPIO_PortOutput(GPIOX, leds);
        lastBlink = TimeNow();
    }

    uint16_t buttons = GPIO_PortInput(GPIOX);
    uint16_t pressed = (buttons & ~prevButtons) >> 8; // detect rising edges
    prevButtons = buttons;

    if (pressed & (BTN_SELECT >> 8)) {
        gameSpeedIdx = (gameSpeedIdx + 1) % NUM_SPEEDS;
        DisplayPrint(1, "Speed: %lums", gameSpeeds[gameSpeedIdx]);
    }
    if (pressed & (BTN_START >> 8)) {
        // Start game
        resetMoles();
        score = 0;
        gameStart = TimeNow();
        lastSpawn = TimeNow();
        DisplayColor(0x00FF00); // Green
        DisplayPrint(0, "Game on!");
        DisplayPrint(1, "Score: 0");
        state = STATE_PLAY;
    }
}

// --------------------------------------------------------

static void playGame(void) {
    uint32_t spawnPeriod = gameSpeeds[gameSpeedIdx];

    // Spawn attempt
    if (TimePassed(lastSpawn) >= spawnPeriod) {
        int idx = rand() % NUM_LEDS;
        if (!moles[idx].active) {
            moles[idx].active = true;
            moles[idx].spawnTime = TimeNow();
        }
        lastSpawn = TimeNow();
    }

    // Handle mole expiration
    for (int i = 0; i < NUM_LEDS; i++) {
        if (moles[i].active && TimePassed(moles[i].spawnTime) >= 4 * spawnPeriod)
            moles[i].active = false;
    }

    // LEDs reflect active moles
    uint8_t ledMask = 0;
    for (int i = 0; i < NUM_LEDS; i++)
        if (moles[i].active) ledMask |= (1 << i);
    GPIO_PortOutput(GPIOX, ledMask);

    // Handle button presses
    uint16_t buttons = GPIO_PortInput(GPIOX);
    uint16_t pressed = (buttons & ~prevButtons) >> 8; // rising edges
    prevButtons = buttons;

    for (int i = 0; i < NUM_LEDS; i++) {
        if (pressed & (1 << i)) { // corresponding hammer pressed
            if (moles[i].active) {
                score++;
                moles[i].active = false;
            } else {
                score--;
            }
            DisplayColor(BLUE);
            DisplayPrint(0, "");
            DisplayPrint(1, "Score: %d", score);
        }
    }

    // End condition
    if (TimePassed(gameStart) >= GAME_DURATION) {
        DisplayColor(0xFF0000); // Red
        DisplayPrint(0, "Time's up!");
        DisplayPrint(1, "Score: %d", score);
        state = STATE_END;
        GPIO_PortOutput(GPIOX, score & 0xFF); // show binary score
    }
}

// --------------------------------------------------------

static void endScreen(void) {
    uint16_t buttons = GPIO_PortInput(GPIOX);
    uint16_t pressed = (buttons & ~prevButtons) >> 8;
    prevButtons = buttons;

    if (pressed) {
        DisplayColor(0x0000FF);
        DisplayPrint(0, "Whack-a-Mole!");
        state = STATE_TITLE;
    }
}

// --------------------------------------------------------

void Task_Game(void) {
    switch (state) {
        case STATE_TITLE: titleScreen(); break;
        case STATE_PLAY:  playGame();   break;
        case STATE_END:   endScreen();  break;
    }
}
