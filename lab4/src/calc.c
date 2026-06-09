// Calculator app
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "calc.h"
#include "display.h"
#include "touchpad.h"

#define NMAX 11

// extern assembly functions
extern uint32_t Arithmetic(uint32_t op, uint32_t a, uint32_t b);
extern uint32_t GCD(uint32_t a, uint32_t b);
extern uint32_t Factorial(uint32_t n);
extern uint32_t Fibonacci(uint32_t n);
extern void     Sort(uint32_t count, uint32_t *arr);
extern uint32_t Average(uint32_t count, uint32_t *arr);

static Press_t operation;
static Entry_t operand[NMAX];
static int     count;
static Entry_t result_int;
static Entry_t result_frac;

static enum {MENU, MATH_MENU, PROMPT, ENTRY, RUN, SHOW, SORT_SHOW, WAIT} state;

static uint32_t sort_index;

// init
void Init_Calc(void) {
    DisplayEnable();
    TouchEnable();
    state = MENU;
}

// runtime
void Task_Calc(void) {

    bool done;
    char buffer[32];

    switch(state) {

    // -------------------------
    // MAIN MENU
    // -------------------------
    case MENU:
        operation = NONE;
        count = 0;
        result_int = 0;
        result_frac = 0;
        for(int i=0;i<NMAX;i++) operand[i] = 0;

        DisplayPrint(CALC,0,"1)Math2)GCD3)Fac");
        DisplayPrint(CALC,1,"4)Fib5)Sort6)Avg");

        state = PROMPT;
        break;

    // -------------------------
    // MATH SUBMENU (Add/Sub/Mul/Div)
    // -------------------------
    case MATH_MENU:
        DisplayPrint(CALC,0,"1:Add 2:Sub");
        DisplayPrint(CALC,1,"3:Mul 4:Div");
        operation = TouchInput(CALC);

        if(operation >=1 && operation <=4) {
            // Remap directly to arithmetic ops
            // op 1=add, 2=sub, 3=mul, 4=div
            DisplayPrint(CALC,0,"Enter num 1:");
            DisplayPrint(CALC,1,"");
            state = ENTRY;
        } else {
            // stay here until valid
            operation = NONE;
        }
        break;

    // -------------------------
    // PROMPT: deciding which submenu or direct function
    // -------------------------
    case PROMPT:
        if(operation == NONE)
            operation = TouchInput(CALC);

        if(operation == 1) {
            // Go into math submenu
            state = MATH_MENU;
            operation = NONE;
            break;
        }

        // normal operations outside submenu
        if(operation == 2) { // GCD
            DisplayPrint(CALC,0,"Enter num 1:");
            DisplayPrint(CALC,1,"");
            state = ENTRY;
        }
        else if(operation == 3) { // FACT
            DisplayPrint(CALC,0,"Enter n:");
            DisplayPrint(CALC,1,"");
            state = ENTRY;
        }
        else if(operation == 4) { // FIB
            DisplayPrint(CALC,0,"Enter n:");
            DisplayPrint(CALC,1,"");
            state = ENTRY;
        }
        else if(operation == 5) { // SORT
            DisplayPrint(CALC,0,"Enter count 1-10:");
            DisplayPrint(CALC,1,"");
            state = ENTRY;
        }
        else if(operation == 6) { // AVERAGE
            DisplayPrint(CALC,0,"Enter count 1-10:");
            DisplayPrint(CALC,1,"");
            state = ENTRY;
        }
        else {
            operation = NONE;
        }

        break;

    // -------------------------
    // ENTRY state (inputs numbers)
    // -------------------------
    case ENTRY: {
        done = TouchEntry(CALC,&operand[count]);
        DisplayPrint(CALC,1,"%u",operand[count]);

        // Determine how many operands needed
        bool is_array = (operation == 5 || operation == 6);
        bool is_two_op = (operation >=1 && operation <=4 || operation == 2);
        bool is_one_op = (operation == 3 || operation == 4);

        if(done) {
            if(is_array) {
                if(count == 0) {
                    uint32_t n = operand[0];
                    if(n>0 && n<=10) {
                        count++;
                        snprintf(buffer,sizeof(buffer),"Enter item 1 of %u:",n);
                        DisplayPrint(CALC,0,"%s",buffer);
                    } else {
                        DisplayPrint(CALC,0,"Invalid Count");
                        operand[0] = 0;
                    }
                } else {
                    count++;
                    if(count < operand[0] + 1) {
                        snprintf(buffer,sizeof(buffer),
                            "Item %d of %u:",count,operand[0]);
                        DisplayPrint(CALC,0,"%s",buffer);
                    } else {
                        state = RUN;
                    }
                }
            }
            else if(is_two_op) {
                count++;
                if(count < 2) {
                    DisplayPrint(CALC,0,"Enter num 2:");
                } else {
                    state = RUN;
                }
            }
            else if(is_one_op) {
                count++;
                state = RUN;
            }
        }
        break;
    }

    // -------------------------
    // RUN: call assembly functions
    // -------------------------
    case RUN:

        DisplayPrint(CALC,0,"Calculating...");
        DisplayPrint(CALC,1,"");

        switch(operation) {

            case 1: result_int = Arithmetic(1,operand[0],operand[1]); break;
            case 2: result_int = GCD(operand[0],operand[1]); break;
            case 3: result_int = Factorial(operand[0]); break;
            case 4: result_int = Fibonacci(operand[0]); break;

            case 5: { // SORT
                Sort(operand[0],&operand[1]);
                sort_index = 1;
                state = SORT_SHOW;
                return;
            }

            case 6: { // AVERAGE
                asm volatile(
                    "mov r0,%[cnt]\n"
                    "mov r1,%[arr]\n"
                    "bl Average\n"
                    "mov %[ri],r0\n"
                    "mov %[rf],r1\n"
                    : [ri]"=r"(result_int), [rf]"=r"(result_frac)
                    : [cnt]"r"(operand[0]), [arr]"r"(&operand[1])
                    : "r0","r1","lr"
                );
                break;
            }

            default: break;
        }

        state = SHOW;
        break;

    // -------------------------
    // SHOW final results
    // -------------------------
    case SHOW:
        if(operation == 6) {
            DisplayPrint(CALC,0,"Average:");
            snprintf(buffer,sizeof(buffer),"%u.%u",result_int,result_frac);
            DisplayPrint(CALC,1,"%s",buffer);
        } else {
            DisplayPrint(CALC,0,"Result:");
            DisplayPrint(CALC,1,"%u",result_int);
        }
        state = WAIT;
        break;

    // -------------------------
    // SORT SHOW (one element per screen)
    // -------------------------
    case SORT_SHOW: {

        uint32_t n = operand[0];
        uint32_t idx = sort_index;

        if(idx == 0 || idx > n) {
            state = MENU;
            break;
        }

        snprintf(buffer,sizeof(buffer),"Sorted %u/%u",idx,n);
        DisplayPrint(CALC,0,"%s",buffer);

        DisplayPrint(CALC,1,"%u",operand[idx]);

        if(TouchInput(CALC) != NONE) {
            if(idx >= n) {
                state = MENU;
            } else {
                sort_index = idx + 1;
            }
        }
        break;
    }

    // -------------------------
    // WAIT
    // -------------------------
    case WAIT:
        if(TouchInput(CALC) != NONE)
            state = MENU;
        break;
    }
}
