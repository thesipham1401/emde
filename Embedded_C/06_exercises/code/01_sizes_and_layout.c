/* 01_sizes_and_layout.c - type sizes, integer promotion, memory sections
 *
 * Build: gcc -std=c99 -Wall -Wextra -o 01_sizes 01_sizes_and_layout.c
 * Companion notes: 01_core_language/01_types_and_memory_layout.md
 */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <limits.h>

/* --- Objects placed in different sections (inspect with: size ./01_sizes) --- */
static uint8_t        bss_array[1024];              /* .bss    : RAM only        */
static uint8_t        data_array[1024] = { 1, 2 };  /* .data   : RAM + Flash     */
static const uint8_t  rodata_array[1024] = { 1, 2 };/* .rodata : Flash only      */

int main(void)
{
    puts("=== Type sizes on this host ===");
    printf("  char       %zu byte(s)   (plain char is %s here)\n",
           sizeof(char), (CHAR_MIN < 0) ? "SIGNED" : "UNSIGNED");
    printf("  short      %zu\n", sizeof(short));
    printf("  int        %zu\n", sizeof(int));
    printf("  long       %zu\n", sizeof(long));
    printf("  long long  %zu\n", sizeof(long long));
    printf("  void*      %zu\n", sizeof(void *));
    printf("  size_t     %zu\n", sizeof(size_t));
    puts("  -> On an 8-bit AVR, int would be 2. This is why we use int32_t.");

    puts("\n=== Fixed-width types are exact everywhere ===");
    printf("  uint8_t %zu, uint16_t %zu, uint32_t %zu, uint64_t %zu\n",
           sizeof(uint8_t), sizeof(uint16_t), sizeof(uint32_t), sizeof(uint64_t));

    puts("\n=== GOTCHA 1: integer promotion ===");
    {
        uint8_t a = 200U;
        uint8_t b = 100U;
        uint8_t truncated = (uint8_t)(a + b);

        printf("  uint8_t a=200, b=100\n");
        printf("  (a + b)             = %d   <- promoted to int, NOT truncated\n", a + b);
        printf("  (uint8_t)(a + b)    = %u   <- truncated to 8 bits\n", truncated);
        printf("  ((a + b) > 255)     = %s   <- TRUE, surprises people\n",
               ((a + b) > 255) ? "true" : "false");
    }

    puts("\n=== GOTCHA 2: ~ on a small type promotes first ===");
    {
        uint8_t  x = 0xFFU;
        uint16_t wrong = (uint16_t)~x;              /* ~x is int 0xFFFFFF00 */
        uint16_t right = (uint16_t)(~(uint16_t)x);  /* still promotes, but we control width */

        printf("  x = 0x%02X\n", x);
        printf("  (uint16_t)~x            = 0x%04X  <- upper bits leaked in\n", wrong);
        printf("  (uint16_t)~(uint16_t)x  = 0x%04X\n", right);
        puts("  -> Always cast to the intended width when complementing.");
    }

    puts("\n=== GOTCHA 3: signed/unsigned comparison ===");
    {
        int      i = -1;
        unsigned u = 1U;
        /* i is converted to a huge unsigned value before comparison */
        printf("  int i=-1, unsigned u=1  ->  (i < u) is %s\n",
               ((unsigned)i < u) ? "true" : "FALSE (!)");
        puts("  -> Compile with -Wsign-compare to catch this.");
    }

    puts("\n=== Memory sections ===");
    printf("  bss_array    (.bss)    1024 bytes RAM,  0 Flash\n");
    printf("  data_array   (.data)   1024 bytes RAM,  1024 Flash  <- costs double!\n");
    printf("  rodata_array (.rodata)    0 bytes RAM,  1024 Flash  <- prefer for tables\n");
    printf("  first bytes: %u %u %u\n",
           bss_array[0], data_array[0], rodata_array[0]);
    puts("  -> Run 'size ./01_sizes' and compare the text/data/bss columns.");

    puts("\n=== Alignment ===");
    printf("  alignof-ish: uint32_t in a struct starts at a multiple of %zu\n",
           sizeof(uint32_t));
    {
        uint8_t buf[10] = {0};
        uint32_t v;
        /* SAFE way to read a 32-bit value at an arbitrary byte offset */
        memcpy(&v, &buf[1], sizeof v);
        printf("  memcpy-based unaligned read OK, v = %u\n", v);
        puts("  -> *(uint32_t*)&buf[1] would be misaligned + strict-aliasing UB.");
    }

    return 0;
}
