// Math routines for Calculator app
.syntax unified
.cpu cortex-m33
.thumb
.section .text

// uint32_t Increment(uint32_t num);
.global Increment
.type Increment, %function
Increment:
add r0, r0, #1
bx lr

// uint32_t Decrement(uint32_t num);
.global Decrement
.type Increment, %function
Decrement:
sub r0, r0, #1
bx lr


// =========================================================================
// 1. Classic 4-Function: Arithmetic
// 		This code was writtedn by hand, no external sources
// =========================================================================
.global Arithmetic
.type Arithmetic, %function
Arithmetic:
    push {lr}
    cmp r0, #1
    beq do_add
    cmp r0, #2
    beq do_sub
    cmp r0, #3
    beq do_mul
    cmp r0, #4
    beq do_div
    mov r0, #0
    b return_arithmetic
do_add:
    add r0, r1, r2
    b return_arithmetic
do_sub:
    sub r0, r1, r2
    b return_arithmetic
do_mul:
    mul r0, r1, r2
    b return_arithmetic
do_div:
    cmp r2, #0
    beq div_by_zero
    udiv r0, r1, r2
    b return_arithmetic
div_by_zero:
    mov r0, #0
return_arithmetic:
    pop {lr}
    bx lr

// =========================================================================
// 2. GCD (Greatest Common Divisor)
// 		Source: Lecture 7, Slide 29 --> compare the two numbers and keep subing one from the other until we reach the GCD
// =========================================================================
.global GCD
.type GCD, %function
GCD:
gcd: CMP r0, r1; 		// a > b?
 	 BEQ end; 			//if a = b, done
 	 BLO less; 			//a < b
	 SUB r0, r0, r1; 	//a = a – b
	 B gcd
less: SUB r1, r1, r0; 	//b = b – a
	 B gcd
end: bx lr

// =========================================================================
// 3. Factorial (Recursive)
// =========================================================================
.global Factorial
.type Factorial, %function
Factorial:
    // --- Base Case Check ---
    cmp r0, #0
    beq return_one // If n == 0, branch to the base case handler.

    // --- Recursive Step: n * Factorial(n-1) ---
    push {r0, lr} // Save current 'n' and the link register onto the stack.
	sub r0, r0, #1 // r0 = n - 1
    bl Factorial   // Make the recursive call. After this call returns, the result of Factorial(n-1) will be in r0.
    pop {r1, lr}   // Pop original 'n' into r1 and the original return address into lr.
    mul r0, r1, r0 // r0 = r1 * r0  Perform the multiplication: n * Factorial(n-1) (i.e., n * result_from_recursive_call)
    bx lr          // final result for this level is in r0. Return to the previous caller.

return_one:
    //base case handler for n=0. Return 1.
    mov r0, #1
    bx lr      // Return. Don't pop here because we didn't push in the base case.

// =========================================================================
// 4. Fibonacci (Iterative)
// =========================================================================
.global Fibonacci
.type Fibonacci, %function
Fibonacci:
    push {r4, r5, r6, lr}
    cmp r0, #0
    beq fib_base_0
    cmp r0, #1
    beq fib_base_1
    mov r4, #0
    mov r5, #1
    mov r6, r0
fib_loop:
    add r0, r4, r5
    mov r4, r5
    mov r5, r0
    sub r6, r6, #1
    cmp r6, #1
    bgt fib_loop
    mov r0, r5
    b return_fibonacci
fib_base_0:
    mov r0, #0
    b return_fibonacci
fib_base_1:
    mov r0, #1
return_fibonacci:
    pop {r4, r5, r6, lr}
    bx lr

// =========================================================================
// 5. Sort Array (Bubble Sort)
// =========================================================================
.global Sort
.type Sort, %function
Sort:
    push {r4, r5, r6, r7, r8, r9, lr} // Save registers

    // Args: r0=count, r1=arr_pointer
    mov r4, r0 // r4 = count
    mov r5, r1 // r5 = arr base pointer

    // Outer loop: controls passes (p from count-1 down to 1)
    sub r6, r4, #1 // r6 = outer loop counter p = count - 1

outer_loop:
    cmp r6, #0
    ble return_sort // If p < 1, all passes are done

    // Inner loop: performs comparisons (j from 0 to p-1)
    mov r7, r6     // r7 = inner loop counter (number of comparisons in this pass)
    mov r8, r5     // r8 = pointer to current element arr[j], starts at base

inner_loop:
    cmp r7, #0
    ble inner_pass_done // If no more comparisons in this pass, go to next outer pass

    // Load adjacent elements arr[j] and arr[j+1]
    ldr r9, [r8]       // r9 = value at current pointer (arr[j])
    ldr r1, [r8, #4]!  // r1 = value at pointer+4 (arr[j+1]). The '!' is optional post-indexing.
                       // A safer way is to load without post-indexing.
    ldr r1, [r8, #4]   // Corrected without post-indexing for clarity.

    // Compare arr[j] and arr[j+1]
    cmp r9, r1 // If arr[j] <= arr[j+1] (for ascending)
    ble no_swap  // No swap needed

    // Swap arr[j] and arr[j+1]
    str r1, [r8]       // arr[j] = arr[j+1]
    str r9, [r8, #4]   // arr[j+1] = arr[j]

no_swap:
    add r8, r8, #4   // Increment pointer to the next element (arr[j] -> arr[j+1])
    sub r7, r7, #1   // Decrement inner loop counter
    b inner_loop

inner_pass_done:
    sub r6, r6, #1 // Decrement outer loop counter (next pass)
    b outer_loop

return_sort:
    pop {r4, r5, r6, r7, r8, r9, lr} // Restore registers
    bx lr

// =========================================================================
// 6. Average
// =========================================================================
.global Average
.type Average, %function
Average:
    push {r4, r5, r6, r7, r8, lr}
    cmp r0, #0
    beq avg_zero_count

    mov r4, r0          // r4 = count (save original count for division)
    mov r5, r1          // r5 = arr pointer
    mov r6, #0          // r6 = sum

sum_loop:
    ldr r7, [r5], #4    // Load element and post-increment pointer
    add r6, r6, r7      // sum += element
    sub r0, r0, #1      // Decrement loop counter (using r0 now)
    cmp r0, #0
    bgt sum_loop

    // 1. Calculate scaled_sum = sum * 10
    mov r8, r6          // r8 = sum
    mov r7, #10         // r7 = 10
    mul r8, r8, r7      // r8 = sum * 10 (e.g., 100)

    // 2. Calculate scaled_avg = scaled_sum / count
    udiv r0, r8, r4     // r0 = scaled_avg (e.g., 100 / 3 = 33)

    // 3. Split scaled_avg into the final integer and fractional parts
    mov r5, r0          // Save scaled_avg (33) into r5
    mov r7, #10         // r7 = 10 (for splitting)

    // Calculate the final integer part
    udiv r0, r5, r7     // r0 = scaled_avg / 10 (e.g., 33 / 10 = 3). This is our final int part.

    // Calculate the final fractional part (remainder of the split)
    mul r1, r0, r7      // r1 = (scaled_avg / 10) * 10 (e.g., 3 * 10 = 30)
    sub r1, r5, r1      // r1 = scaled_avg - r1 (e.g., 33 - 30 = 3). This is our final frac part.

    b return_average

avg_zero_count:
    mov r0, #0
    mov r1, #0

return_average:
    pop {r4, r5, r6, r7, r8, lr}
    bx lr





