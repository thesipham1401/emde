# Bare Metal 04 — Startup Code & Linker Scripts

Understanding what happens before `main()` separates people who can debug a dead board from people who can't.

## 1. From reset to `main()`
1. **Reset.** The core reads the **initial stack pointer** from address 0x00000000 and the **reset vector** (address of `Reset_Handler`) from 0x00000004. (On Cortex-M; other cores jump to a fixed reset address instead.)
2. **`Reset_Handler` runs.** In C, typically:
   - Optionally configure clocks/PLL early (`SystemInit`) and set `VTOR` if the vector table moved.
   - **Copy `.data`** from its load address in Flash to its run address in RAM.
   - **Zero `.bss`.**
   - Initialize the FPU if present; enable caches on larger parts.
   - Call C++ static constructors (`__libc_init_array`) if applicable.
   - Call `main()`.
3. **`main()` never returns.** If it does, the startup code traps in an infinite loop.

```c
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss;

void Reset_Handler(void)
{
    uint32_t *src = &_sidata;                 /* .data init values in Flash */
    uint32_t *dst = &_sdata;
    while (dst < &_edata) { *dst++ = *src++; }   /* copy .data  */

    dst = &_sbss;
    while (dst < &_ebss) { *dst++ = 0UL; }       /* zero .bss   */

    SystemInit();
    main();
    for (;;) { }                                 /* never return */
}
```
**Key insight:** globals are not magically initialized — this loop does it. Anything you rely on *before* this runs (e.g. a variable used inside `SystemInit`) is uninitialized. And this is why `.data` costs both Flash and RAM: Flash holds the initial values, RAM holds the working copy.

## 2. The linker script (`.ld`)
The linker script defines the memory map and places each section. A minimal GNU ld script:

```ld
ENTRY(Reset_Handler)

MEMORY
{
  FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
  RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);      /* stack starts at top of RAM */

SECTIONS
{
  .isr_vector : { KEEP(*(.isr_vector)) } >FLASH   /* KEEP: never garbage-collect */

  .text : {
    *(.text*)
    *(.rodata*)                                   /* const data stays in Flash */
    . = ALIGN(4);
    _etext = .;
  } >FLASH

  /* .data: runs in RAM (>RAM), but its initial image is stored in Flash (AT> FLASH) */
  .data : AT(_etext) {
    . = ALIGN(4);
    _sdata = .;
    *(.data*)
    . = ALIGN(4);
    _edata = .;
  } >RAM
  _sidata = LOADADDR(.data);                      /* where the copy comes from */

  .bss : {
    . = ALIGN(4);
    _sbss = .;
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
  } >RAM

  /* Fail the build if RAM is overcommitted */
  ._user_heap_stack : {
    . = ALIGN(8);
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >RAM
}
```

**The two-address concept (VMA vs LMA)** is the part worth internalizing: `.data` has a **run address** in RAM (VMA) and a **load address** in Flash (LMA). `AT(...)`/`LOADADDR` express this, and the startup copy loop bridges them. Symbols like `_sdata` are defined by the *linker*, not by C — which is why startup code declares them `extern uint32_t` and takes their **addresses** (`&_sdata`), never their values.

## 3. Placing things deliberately
```c
/* Put a buffer in a specific RAM region (e.g. DMA-capable SRAM2) */
uint8_t dma_buf[256] __attribute__((section(".sram2"), aligned(32)));

/* Keep a symbol the linker would otherwise garbage-collect */
__attribute__((used)) static const char build_id[] = "v1.2.3";

/* Function in RAM for speed (or to run while erasing Flash) */
__attribute__((section(".ramfunc"), long_call)) void fast_isr(void) { }
```
Running code from RAM matters when you erase/write internal Flash — the Flash controller stalls fetches, so the erase routine itself must not live in Flash.

Enable `-ffunction-sections -fdata-sections` with `-Wl,--gc-sections` to strip unused code — one of the easiest large flash savings available.

## 4. Stack: the silent killer
The stack usually starts at the top of RAM and grows **down** toward `.bss`. Nothing stops it from running into your globals — no MMU, no guard page by default. Symptoms of overflow: corrupted variables that "change by themselves," random hard faults, behavior that shifts when you add a local.

Mitigations:
1. **Static analysis:** `-fstack-usage` emits per-function stack usage; combine with a call-graph tool for worst-case depth.
2. **Painting:** fill the stack with a pattern (`0xDEADBEEF`) at startup, later scan for the high-water mark.
3. **A guard region:** reserve a small block below the stack filled with a known pattern; check it periodically.
4. **MPU:** on parts with one, map an unmapped/no-access region below the stack so overflow faults immediately instead of corrupting silently.
5. Reserve headroom for **worst-case ISR nesting** — ISRs run on the same stack (MSP) unless you use PSP for tasks.

## 5. Reading the map file
Generate with `-Wl,-Map=firmware.map`. It tells you where every symbol landed and how much each object file contributes — the fastest way to find what's eating your flash or RAM.
```bash
arm-none-eabi-size firmware.elf         # text (Flash) / data (Flash+RAM) / bss (RAM)
arm-none-eabi-nm --size-sort -S firmware.elf | tail -20
```
Interpretation: **Flash used = text + data**; **RAM used = data + bss** (+ stack + heap at runtime).

## Self-check
1. What are the first two words at the Cortex-M reset address used for?
2. What two jobs must startup code do before `main()`, and why is each necessary?
3. Explain VMA vs LMA for `.data`, and which linker symbols express them.
4. Why does startup code take the *address* of `_sdata` rather than its value?
5. Give three ways to detect or prevent stack overflow.
6. From `arm-none-eabi-size` output, how do you compute Flash and RAM usage?
