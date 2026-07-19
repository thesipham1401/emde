# Bare Metal 01 — Memory-Mapped I/O

## 1. The idea
Peripherals appear as memory addresses. Reading/writing those addresses drives hardware instead of storing data. A GPIO port, a UART, a timer — each is a block of registers at a fixed base address documented in the MCU reference manual.

## 2. Three ways to declare a register
**(a) Macro on a cast pointer — common in vendor headers**
```c
#define GPIOA_BASE   (0x40020000UL)
#define GPIOA_MODER  (*(volatile uint32_t *)(GPIOA_BASE + 0x00UL))
#define GPIOA_ODR    (*(volatile uint32_t *)(GPIOA_BASE + 0x14UL))

GPIOA_MODER |= (1UL << 10);   /* reads like a variable */
```

**(b) Struct overlay — the CMSIS style, preferred**
```c
typedef struct {
    volatile uint32_t MODER;    /* offset 0x00 */
    volatile uint32_t OTYPER;   /* offset 0x04 */
    volatile uint32_t OSPEEDR;  /* offset 0x08 */
    volatile uint32_t PUPDR;    /* offset 0x0C */
    volatile uint32_t IDR;      /* offset 0x10 — input,  read-only  */
    volatile uint32_t ODR;      /* offset 0x14 — output */
    volatile uint32_t BSRR;     /* offset 0x18 — atomic set/reset  */
} GPIO_TypeDef;

#define GPIOA ((GPIO_TypeDef *)0x40020000UL)

GPIOA->ODR |= (1UL << 5);
```
The struct's member offsets must match the hardware map exactly — declare **every** register including reserved gaps:
```c
    volatile uint32_t CR1;
    uint32_t RESERVED0[2];      /* 0x04..0x0B unused — keeps offsets correct */
    volatile uint32_t CR2;
```
Guard it: `_Static_assert(offsetof(GPIO_TypeDef, BSRR) == 0x18, "map mismatch");`

Read-only registers should be `volatile const uint32_t` (`__IM` in CMSIS); write-only ones `volatile uint32_t` (`__OM`); read-write `__IOM`. Marking `IDR` as `const` makes an accidental write a compile error.

**(c) Pointer variable — for runtime-selected instances**
```c
volatile uint32_t *const reg = (volatile uint32_t *)addr;
```

## 3. `volatile` is mandatory here
Without it, the compiler may cache, reorder, or delete accesses:
```c
uint32_t *SR = (uint32_t *)0x40000000U;     /* missing volatile */
while ((*SR & BUSY) != 0U) { }              /* read once → infinite loop */
```
Every register declaration gets `volatile`. See file 02 for what it does *not* buy you.

## 4. Typical driver sequence
Peripherals almost always need this order:
1. **Enable the clock** to the peripheral (a gated clock means writes silently do nothing — the #1 "my code does nothing" cause).
2. **Configure pins** (mux/alternate function, direction, pull-ups, speed).
3. **Configure the peripheral** (baud rate, prescaler, mode) *while it is disabled*.
4. **Enable interrupts** in the peripheral and in the interrupt controller (NVIC).
5. **Enable the peripheral**.

```c
RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;        /* 1. clock on */
(void)RCC->AHB1ENR;                          /*    read back: ensure it took effect */

GPIOA->MODER &= ~(3UL << (5U * 2U));         /* 2. clear mode bits for pin 5 */
GPIOA->MODER |=  (1UL << (5U * 2U));         /*    set to output */

GPIOA->BSRR = (1UL << 5);                    /* set pin 5 atomically */
GPIOA->BSRR = (1UL << (5U + 16U));           /* clear pin 5 atomically */
```
The read-back after a clock enable is a real, documented erratum workaround on several families — the write may need a cycle or two to land before the peripheral responds.

## 5. Register access rules of thumb
- **Respect access width.** A register documented as 32-bit must be accessed as 32-bit; byte access may be ignored or fault.
- **Don't read-modify-write W1C or read-clears registers** (see Core 05). Write the single bit, or read once into a local.
- **Use atomic set/clear registers** (BSRR-style) where provided — no RMW, ISR-safe.
- **Keep a RAM shadow** for write-only registers.
- **Mask reserved bits**; write them as the manual specifies (usually 0).
- **Order matters**: `volatile` guarantees the compiler won't reorder volatile accesses relative to each other, but the *CPU/bus* may still reorder or buffer. On Cortex-M use `__DSB()`/`__DMB()` when a write must complete before a subsequent action (e.g. before enabling an interrupt or entering sleep).

## 6. Testing register code on a host
You can develop and unit-test driver logic without hardware by pointing the "register base" at a RAM struct:
```c
static GPIO_TypeDef fake_gpio;
#define GPIOA (&fake_gpio)     /* in the test build only */
```
Then assert on the resulting bit patterns. `code/07_register_sim.c` does exactly this — it simulates a peripheral in RAM so you can practice the idioms and see W1C behavior without a board.

## Self-check
1. Give two ways to declare a hardware register and one advantage of the struct overlay.
2. Why must reserved gaps be declared in the register struct?
3. List the five steps of a typical peripheral bring-up, in order.
4. What is the single most common reason a peripheral appears dead?
5. Why is `GPIOA->BSRR = BIT(5)` preferable to `GPIOA->ODR |= BIT(5)`?
