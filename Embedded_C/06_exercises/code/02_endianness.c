/* 02_endianness.c - byte order, and portable serialization
 *
 * Build: gcc -std=c99 -Wall -Wextra -o 02_endian 02_endianness.c
 * Companion notes: 01_core_language/01_types_and_memory_layout.md
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>

static bool host_is_little_endian(void)
{
    const uint32_t v = 0x01020304UL;
    uint8_t b[4];
    memcpy(b, &v, sizeof b);
    return (b[0] == 0x04U);
}

/* Portable serialization: produces the same bytes on ANY host endianness,
 * because it works on the *value* with shifts, never on its memory image. */
static void store_be32(uint8_t *out, uint32_t v)
{
    out[0] = (uint8_t)(v >> 24);
    out[1] = (uint8_t)(v >> 16);
    out[2] = (uint8_t)(v >>  8);
    out[3] = (uint8_t)(v      );
}

static void store_le32(uint8_t *out, uint32_t v)
{
    out[0] = (uint8_t)(v      );
    out[1] = (uint8_t)(v >>  8);
    out[2] = (uint8_t)(v >> 16);
    out[3] = (uint8_t)(v >> 24);
}

static uint32_t load_be32(const uint8_t *in)
{
    return ((uint32_t)in[0] << 24) | ((uint32_t)in[1] << 16) |
           ((uint32_t)in[2] <<  8) | ((uint32_t)in[3]      );
}

static uint32_t bswap32(uint32_t v)
{
    return ((v & 0x000000FFUL) << 24) | ((v & 0x0000FF00UL) << 8) |
           ((v & 0x00FF0000UL) >>  8) | ((v & 0xFF000000UL) >> 24);
}

static void dump(const char *label, const uint8_t *b, size_t n)
{
    printf("  %-22s", label);
    for (size_t i = 0U; i < n; i++) { printf("%02X ", b[i]); }
    putchar('\n');
}

int main(void)
{
    const uint32_t value = 0x12345678UL;
    uint8_t raw[4], be[4], le[4];

    printf("=== Host byte order ===\n");
    printf("  This machine is %s-endian\n",
           host_is_little_endian() ? "LITTLE" : "BIG");

    printf("\n=== Value 0x%08X in memory vs serialized ===\n", value);
    memcpy(raw, &value, sizeof raw);
    store_be32(be, value);
    store_le32(le, value);

    dump("raw memory image:", raw, 4);   /* depends on host! */
    dump("store_be32():", be, 4);        /* always 12 34 56 78 */
    dump("store_le32():", le, 4);        /* always 78 56 34 12 */
    puts("  -> Only the raw image changes across machines. Never memcpy a");
    puts("     multi-byte value onto a bus and assume the peer agrees.");

    printf("\n=== Round trip ===\n");
    printf("  load_be32(store_be32(v)) = 0x%08X  %s\n",
           load_be32(be), (load_be32(be) == value) ? "OK" : "FAIL");

    printf("\n=== Byte swap ===\n");
    printf("  bswap32(0x%08X) = 0x%08X\n", value, bswap32(value));
    printf("  double swap restores: 0x%08X  %s\n",
           bswap32(bswap32(value)),
           (bswap32(bswap32(value)) == value) ? "OK" : "FAIL");

    puts("\n=== Why this matters ===");
    puts("  CAN/Ethernet frames, file formats, and EEPROM images all cross");
    puts("  a boundary. Serialize field-by-field with shifts, every time.");

    return 0;
}
