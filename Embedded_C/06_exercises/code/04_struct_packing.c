/* 04_struct_packing.c - padding, alignment, member ordering, unions, bitfields
 *
 * Build: gcc -std=c99 -Wall -Wextra -o 04_struct 04_struct_packing.c
 * Companion notes: 01_core_language/04_structs_unions_bitfields.md
 */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

/* Same members, different order -> different size */
struct bad_order  { uint8_t  a; uint32_t b; uint8_t  c; };
struct good_order { uint32_t b; uint8_t  a; uint8_t  c; };

/* Packed removes padding but costs portability and alignment safety */
struct __attribute__((packed)) packed_fmt { uint8_t a; uint32_t b; uint8_t c; };

/* Tagged union: only one variant live at a time */
typedef enum { MSG_ENGINE = 0, MSG_THERMAL } msg_type_t;

typedef struct {
    msg_type_t type;                 /* the TAG - tells you which member is valid */
    union {
        struct { uint16_t rpm; }   engine;
        struct { int16_t  temp_c; } thermal;
        uint8_t raw[4];
    } payload;
} msg_t;

/* Register view: whole word vs named bits (bitfield layout is NOT portable) */
typedef union {
    uint32_t word;
    struct {
        uint32_t enable : 1;
        uint32_t mode   : 2;
        uint32_t rsvd   : 29;
    } bits;
} ctrl_reg_t;

/* Portable equivalent: explicit masks and shifts */
#define CTRL_ENABLE_Pos  0U
#define CTRL_ENABLE_Msk  (1UL << CTRL_ENABLE_Pos)
#define CTRL_MODE_Pos    1U
#define CTRL_MODE_Msk    (3UL << CTRL_MODE_Pos)

static uint32_t ctrl_set_mode(uint32_t reg, uint32_t mode)
{
    /* the trailing mask stops an oversized 'mode' corrupting neighbours */
    return (reg & ~CTRL_MODE_Msk) | ((mode << CTRL_MODE_Pos) & CTRL_MODE_Msk);
}

int main(void)
{
    puts("=== Member order changes struct size ===");
    printf("  struct bad_order  {u8; u32; u8;} = %zu bytes\n", sizeof(struct bad_order));
    printf("    offsets: a=%zu b=%zu c=%zu\n",
           offsetof(struct bad_order, a),
           offsetof(struct bad_order, b),
           offsetof(struct bad_order, c));
    printf("  struct good_order {u32; u8; u8;} = %zu bytes\n", sizeof(struct good_order));
    printf("    offsets: b=%zu a=%zu c=%zu\n",
           offsetof(struct good_order, b),
           offsetof(struct good_order, a),
           offsetof(struct good_order, c));
    puts("  -> Order members largest to smallest. Free RAM savings.");

    puts("\n=== Packed struct ===");
    printf("  struct packed_fmt = %zu bytes (no padding)\n", sizeof(struct packed_fmt));
    puts("  Costs: non-standard attribute, slower access, and &s.b may be");
    puts("  misaligned -> hard fault on Cortex-M0. Prefer explicit serialization.");

    puts("\n=== Trailing padding keeps array elements aligned ===");
    {
        struct bad_order arr[3];
        printf("  sizeof(arr[3]) = %zu = 3 * %zu\n", sizeof(arr), sizeof(struct bad_order));
    }

    puts("\n=== Tagged union saves RAM ===");
    {
        msg_t m;
        memset(&m, 0, sizeof m);       /* clear padding too, before CRC/transmit */
        m.type = MSG_ENGINE;
        m.payload.engine.rpm = 3000U;

        printf("  sizeof(msg_t) = %zu (union payload = %zu)\n",
               sizeof(msg_t), sizeof(m.payload));
        switch (m.type) {                        /* ALWAYS switch on the tag */
            case MSG_ENGINE:  printf("  engine.rpm    = %u\n", m.payload.engine.rpm); break;
            case MSG_THERMAL: printf("  thermal.temp  = %d\n", m.payload.thermal.temp_c); break;
            default:          puts("  corrupt tag -> safe state"); break;
        }
    }

    puts("\n=== Bitfields: convenient, NOT portable ===");
    {
        ctrl_reg_t r;
        r.word = 0UL;
        r.bits.enable = 1U;
        r.bits.mode   = 2U;
        printf("  after enable=1, mode=2 : word = 0x%08X\n", r.word);
        puts("  Bit ALLOCATION ORDER is implementation-defined - another");
        puts("  compiler may produce a different word. Never map to hardware.");
    }

    puts("\n=== Portable equivalent with masks/shifts ===");
    {
        uint32_t reg = 0UL;
        reg |= CTRL_ENABLE_Msk;
        reg = ctrl_set_mode(reg, 2UL);
        printf("  after enable + mode=2  : reg  = 0x%08X\n", reg);
        printf("  read mode back         : %u\n",
               (unsigned)((reg & CTRL_MODE_Msk) >> CTRL_MODE_Pos));
        printf("  oversized mode=7 is masked to : %u\n",
               (unsigned)((ctrl_set_mode(reg, 7UL) & CTRL_MODE_Msk) >> CTRL_MODE_Pos));
    }

    puts("\n=== Compile-time layout guard ===");
    puts("  _Static_assert(sizeof(struct good_order) == 8, \"layout changed\");");
    puts("  -> Catches an accidental member insertion at build time, free.");

    return 0;
}
