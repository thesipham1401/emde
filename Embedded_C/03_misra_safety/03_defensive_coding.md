# MISRA 03 — Defensive Coding Patterns

Rules keep you out of trouble; these patterns keep the system alive when something still goes wrong.

## 1. Validate at the boundary
Check parameters where untrusted data enters the module — not in every internal helper (that just costs cycles and hides intent).
```c
int32_t sensor_read(const sensor_t *s, uint16_t *out)
{
    if ((s == NULL) || (out == NULL)) { return ERR_PARAM; }
    if (s->state != STATE_READY)      { return ERR_STATE; }
    ...
}
```
Return an error code; don't just fail silently. Use a project-wide error enum, not scattered magic numbers.

## 2. Make errors impossible to ignore
```c
/* Force the caller to look at the result */
#define MUST_CHECK __attribute__((warn_unused_result))
MUST_CHECK int32_t flash_write(uint32_t addr, const uint8_t *d, size_t n);

/* When ignoring is genuinely intended, say so (MISRA 17.7) */
(void)uart_flush();
```

## 3. Bounded everything
Every loop must have a provable upper bound — an infinite loop waiting on hardware is a hang, not an error:
```c
/* BAD: hangs forever if the peripheral dies */
while ((UART->SR & TXE) == 0U) { }

/* GOOD: bounded, with a defined failure path */
uint32_t timeout = TIMEOUT_CYCLES;
while (((UART->SR & TXE) == 0U) && (timeout > 0U)) { timeout--; }
if (timeout == 0U) { return ERR_TIMEOUT; }
```
Same principle for retries, buffer scans, and protocol parsers.

## 4. Fail safe, and define what "safe" means
Every module needs a documented safe state — outputs off, actuator neutral, a defined fallback value. On a detected fault: enter that state, record the fault, and let a supervisor decide whether to recover or reset.
```c
static void enter_safe_state(fault_code_t f)
{
    motor_disable();          /* actuators to a known-safe condition first */
    fault_log(f);             /* record for diagnostics                    */
    /* then: attempt recovery, or let the watchdog reset us                */
}
```
Order matters: make the physical system safe *before* doing bookkeeping.

## 5. Defensive checks that catch the "impossible"
```c
switch (state) {
    case STATE_IDLE:  handle_idle();  break;
    case STATE_RUN:   handle_run();   break;
    case STATE_FAULT: handle_fault(); break;
    default:
        /* unreachable by design — but memory corruption/SEU makes it reachable */
        enter_safe_state(FAULT_BAD_STATE);
        break;
}
```
In safety code the `default` is not dead code — it's the corruption detector. Same for `else` on an `if/else if` chain (Rule 15.7).

## 6. Compile-time checks over runtime checks
```c
_Static_assert(sizeof(msg_t) == 8U, "protocol struct size changed");
_Static_assert((RB_SIZE & (RB_SIZE - 1U)) == 0U, "must be power of two");
```
Free at runtime, and impossible to ignore. Pre-C11 idiom: `typedef char assert_name[(cond) ? 1 : -1];`

## 7. Redundancy for critical data
Protect variables that must not silently corrupt:
```c
typedef struct { uint32_t value; uint32_t inverse; } safe_u32_t;   /* store complement */

static bool safe_get(const safe_u32_t *v, uint32_t *out) {
    if ((v->value ^ v->inverse) != 0xFFFFFFFFUL) { return false; }  /* corruption */
    *out = v->value;
    return true;
}
```
Also common: CRC over a config block checked at startup and periodically; storing critical NVM data in two locations. This is the same idea as AUTOSAR's E2E protection, applied in-memory.

## 8. Watchdog discipline
The watchdog must prove the *whole system* is alive, not just that one loop spins:
```c
/* BAD: a hung task still gets petted */
void main_loop(void) { for(;;) { wdt_reset(); do_work(); } }

/* GOOD: every critical task must check in */
static volatile uint32_t task_flags;
#define TASK_A_OK  BIT(0)
#define TASK_B_OK  BIT(1)
#define ALL_TASKS  (TASK_A_OK | TASK_B_OK)

void supervisor(void) {
    if ((task_flags & ALL_TASKS) == ALL_TASKS) {
        task_flags = 0U;
        wdt_reset();                /* only when everyone reported */
    }
}
```
This mirrors AUTOSAR's WdgM alive supervision. Never pet the watchdog from an ISR that runs regardless of application health — that defeats the entire mechanism.

## 9. Initialization discipline
- Initialize every variable at declaration.
- Don't rely on `.bss` zeroing for anything safety-relevant — set it explicitly.
- Have a defined power-on self-test (RAM march test, Flash CRC, register readback) where the standard requires it.

## 10. Error-code conventions
```c
typedef enum {
    ERR_OK = 0,
    ERR_PARAM = -1,
    ERR_TIMEOUT = -2,
    ERR_STATE = -3,
    ERR_HW = -4
} err_t;
```
One enum project-wide; `ERR_OK == 0` so `if (err != ERR_OK)` reads naturally. Propagate errors up to a level that can actually decide what to do — don't swallow them in a leaf function.

## Self-check
1. Where should parameter validation live, and why not everywhere?
2. Rewrite an unbounded hardware-poll loop defensively.
3. Why is a `default:` case not dead code in safety-critical software?
4. Give two ways to protect a critical variable against silent corruption.
5. What's wrong with petting the watchdog inside a timer ISR?
6. What must happen first when entering a safe state, and why?
