# Core 02 — Pointers

Pointers are where embedded C lives: registers, buffers, callbacks, DMA descriptors. Fluency here is non-negotiable.

## 1. Reading declarations — the right-left rule
Start at the identifier, go right when you can, left when you must.

```c
int *p;                  // p is a pointer to int
int **pp;                // pointer to pointer to int
int arr[10];             // array of 10 int
int *ap[10];             // array of 10 pointers to int
int (*pa)[10];           // pointer to an array of 10 int
int (*fp)(int, int);     // pointer to function taking (int,int) returning int
int *f(int);             // function taking int, returning pointer to int
```

## 2. `const` placement — read right to left
```c
const char *p;          // pointer to const char   — *p is read-only, p can move
char const *p;          // identical to the above
char * const p;         // const pointer to char   — p is fixed, *p is writable
const char * const p;   // const pointer to const char — both fixed
```
Mnemonic: **`const` binds to whatever is immediately to its left; if nothing is to its left, it binds right.**

Hardware idiom you'll meet constantly:
```c
volatile uint32_t * const REG = (volatile uint32_t *)0x40021000U;
/* the address is fixed (const pointer); the pointed-to value changes (volatile) */
```

## 3. Arrays vs pointers — they are not the same
An array *decays* to a pointer to its first element in most expressions, which hides the difference:
```c
int a[10];
int *p = a;              // decay: p = &a[0]
sizeof(a);               // 40  — the whole array
sizeof(p);               // 4/8 — just a pointer
```
**Consequence:** you cannot compute an array's length inside a function that receives it as a parameter — the size information is gone. Always pass the length explicitly:
```c
void process(const uint8_t *data, size_t len);   // correct
void bad(uint8_t data[10]);                       // the '10' is decoration; it's still a pointer
```
The `ARRAY_SIZE` macro works only where the array is in scope as an array:
```c
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
```

## 4. Pointer arithmetic
Arithmetic is in **units of the pointed-to type**, not bytes:
```c
uint32_t *p = (uint32_t *)0x1000;
p + 1;    // 0x1004, not 0x1001
```
Legal: pointer ± integer within an array (and one-past-the-end); subtracting two pointers into the same array (yields `ptrdiff_t`). Everything else — comparing unrelated pointers, going more than one past the end — is UB.

## 5. Function pointers & dispatch tables
Central to embedded design: ISR vectors, state machines, driver abstraction, command tables.

```c
typedef void (*handler_t)(uint8_t arg);

static void on_start(uint8_t a) { (void)a; }
static void on_stop (uint8_t a) { (void)a; }

static const handler_t table[] = { on_start, on_stop };   // in Flash (const!)

/* dispatch */
if (cmd < ARRAY_SIZE(table)) { table[cmd](arg); }
```
Note `const` on the table — it belongs in Flash, not RAM. A jump table like this replaces a long `switch` and gives predictable, constant-time dispatch.

A driver "interface" is just a struct of function pointers:
```c
typedef struct {
    int32_t (*init)(void);
    int32_t (*write)(const uint8_t *buf, size_t len);
    int32_t (*read)(uint8_t *buf, size_t len);
} uart_ops_t;
```

## 6. `void *`, opaque handles, and callbacks with context
`void *` converts to/from any object pointer without a cast (in C). Used for generic containers and callback context:
```c
typedef void (*cb_t)(void *ctx, uint8_t evt);
void register_cb(cb_t cb, void *ctx);   /* ctx passed back verbatim */
```
Do **not** cast a function pointer to `void *` — that's not guaranteed to work; use a function-pointer type.

**Opaque handle pattern** (hides implementation, no dynamic allocation):
```c
/* uart.h */
typedef struct uart_s uart_t;          // incomplete type — caller can't see inside
uart_t *uart_get(uint8_t idx);
int32_t uart_write(uart_t *u, const uint8_t *b, size_t n);

/* uart.c */
struct uart_s { volatile uint32_t *regs; uint8_t idx; };
static uart_t instances[3];            // static storage, no malloc
uart_t *uart_get(uint8_t idx) { return (idx < 3u) ? &instances[idx] : NULL; }
```

## 7. Common pointer bugs
| Bug | Example | Consequence |
|-----|---------|-------------|
| Returning address of a local | `int *f(void){int x; return &x;}` | Dangling pointer — UB |
| Use after free | `free(p); *p = 1;` | Corruption |
| Off-by-one | `for (i=0;i<=n;i++) a[i]=0;` | Overflow past end |
| Null deref | Missing `if (p != NULL)` | Hard fault |
| Strict aliasing violation | `*(float*)&int_var` | Wrong code at `-O2` |
| Losing `volatile` via a cast | `*(uint32_t*)REG` | Optimizer removes access |

**Strict aliasing:** accessing an object through a pointer of an incompatible type is UB; the optimizer assumes it can't happen. Use `memcpy` (or a `union`, which is allowed in C) for type punning:
```c
float f; uint32_t bits;
memcpy(&bits, &f, sizeof bits);   // safe, and optimizes to a register move
```

## Self-check
1. Read aloud: `const uint8_t * const p;` — what is fixed, what isn't?
2. Why can't a function determine the length of an array parameter?
3. `uint32_t *p = (uint32_t*)0x2000; p += 2;` — what address now?
4. Declare a pointer to a function taking `(uint8_t, uint8_t)` returning `int16_t`.
5. Why should a dispatch table be `const`, and what is the safe way to type-pun a float to its bits?
