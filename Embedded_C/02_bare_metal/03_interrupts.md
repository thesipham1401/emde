# Bare Metal 03 — Interrupts & ISRs

## 1. How an interrupt happens (Cortex-M)
1. A peripheral asserts its interrupt line; the NVIC latches it as *pending*.
2. If enabled and its priority beats the current level, the core **stacks** R0–R3, R12, LR, PC, xPSR automatically.
3. The core loads the handler address from the **vector table** and branches to it.
4. Your ISR runs. It must clear the peripheral's flag, or the interrupt re-fires immediately.
5. On return, the special `EXC_RETURN` value in LR triggers automatic unstacking.

Because the core stacks the caller-saved registers itself, a Cortex-M ISR is a **plain C function** — no special keyword needed:
```c
void TIM2_IRQHandler(void)          /* name must match the vector table entry */
{
    if ((TIM2->SR & TIM_SR_UIF) != 0UL) {
        TIM2->SR = ~TIM_SR_UIF;     /* W1C-style clear — write, do NOT |= */
        g_tick++;                   /* keep it short */
    }
}
```
Other architectures (AVR, PIC, some others) need attributes/pragmas like `__interrupt` or `ISR(VECT)`.

## 2. ISR design rules
- **Short.** Anything slow belongs in the main loop / a task. Long ISRs raise latency for everything else.
- **Clear the flag** — early, and correctly (W1C: assign, don't OR).
- **No blocking.** No busy-wait on another peripheral, no `while` on a flag that another ISR must set.
- **No `malloc`/`free`**, no `printf` (non-reentrant, huge, slow, may block on a UART).
- **No floating point** unless the FPU context is saved (or lazy stacking is configured) — otherwise you corrupt main-context FP registers.
- **Share data via `volatile`** plus the concurrency discipline in file 02.
- **Beware reentrancy**: any function called from both ISR and main must be reentrant (no non-const statics, no shared globals without protection).
- **Keep the stack shallow.** Deep call chains inside an ISR multiply worst-case stack usage — and ISRs can nest.

## 3. The deferred-work pattern (do this)
```c
static volatile bool g_data_ready = false;
static volatile uint16_t g_sample;

void ADC_IRQHandler(void) {
    ADC->SR = ~ADC_SR_EOC;              /* clear flag        */
    g_sample = (uint16_t)ADC->DR;       /* grab data fast    */
    __DMB();                            /* publish data...   */
    g_data_ready = true;                /* ...then the flag  */
}

int main(void) {
    for (;;) {
        if (g_data_ready) {
            g_data_ready = false;       /* clear before processing */
            uint16_t s = g_sample;
            heavy_filter(s);            /* slow work in main context */
        }
    }
}
```
The ISR does the minimum; the main loop does the work. Note the ordering: publish data, barrier, then set the flag — and clear the flag *before* reading, so a sample arriving mid-processing isn't lost silently.

## 4. Priorities & nesting (Cortex-M)
- **Lower numeric value = higher priority.** Priority 0 is the most urgent.
- Only the top N bits of the priority byte are implemented (often 4 → 16 levels). Always set priorities via CMSIS `NVIC_SetPriority()` rather than writing raw values.
- **Preemption vs sub-priority**: `NVIC_SetPriorityGrouping()` splits the field. Preemption priority decides who can interrupt whom; sub-priority only breaks ties among simultaneously pending interrupts.
- A higher-priority interrupt **preempts** a running ISR (nesting). Budget stack for the worst-case nesting depth.
- `BASEPRI` masks interrupts below a threshold — the preferred critical-section tool on M3+ because it leaves urgent (e.g. safety) interrupts enabled, unlike PRIMASK which masks everything.

## 5. Latency
Worst-case interrupt latency ≈ core stacking cycles + longest period interrupts are disabled + higher-priority ISR execution time. This is why critical sections must be short. In hard-real-time or safety systems you must *analyze* this, not guess.

## 6. The vector table
An array of function pointers at a known address (start of Flash, or relocated via `VTOR`), starting with the initial stack pointer and the reset vector:
```c
extern uint32_t _estack;
void Reset_Handler(void);
void Default_Handler(void);

/* weak aliases let real handlers override the default */
void NMI_Handler(void)       __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler(void) __attribute__((weak, alias("Default_Handler")));
void TIM2_IRQHandler(void)   __attribute__((weak, alias("Default_Handler")));

__attribute__((section(".isr_vector"), used))
void (* const g_vectors[])(void) = {
    (void (*)(void))&_estack,   /* 0x00: initial MSP */
    Reset_Handler,              /* 0x04: reset       */
    NMI_Handler,
    HardFault_Handler,
    /* ... */
    TIM2_IRQHandler,
};
```
The **weak alias** mechanism is why simply defining `void TIM2_IRQHandler(void)` in your code hooks the interrupt: the strong symbol replaces the weak default at link time. Misspell the name and you get no error — the interrupt silently goes to `Default_Handler` (usually an infinite loop). That misspelling is a classic multi-hour bug.

## 7. Enabling an interrupt — the full path
Three separate gates, all required:
1. **Peripheral level:** set the interrupt-enable bit in the peripheral (`TIM2->DIER |= TIM_DIER_UIE`).
2. **NVIC level:** `NVIC_SetPriority(TIM2_IRQn, 5); NVIC_EnableIRQ(TIM2_IRQn);`
3. **Global level:** interrupts enabled (`__enable_irq()` / PRIMASK clear).

Forgetting any one produces "my ISR never runs." Also clear any stale pending flag before enabling (`NVIC_ClearPendingIRQ`) so you don't take a spurious interrupt immediately.

## Self-check
1. Why is a Cortex-M ISR an ordinary C function?
2. List five things an ISR must not do.
3. Show the deferred-work pattern and explain the ordering of data write, barrier, and flag.
4. On Cortex-M, is priority 0 high or low? What's the difference between preemption and sub-priority?
5. Why does a misspelled `IRQHandler` name fail silently, and what mechanism causes it?
6. Name the three gates that must all be open for an interrupt to reach your handler.
