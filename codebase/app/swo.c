/* printf over SWO (ITM port 0), viewed in VS Code's "SWO: printf" terminal. */
#include <stdint.h>

#define ITM_STIM0_32 (*(volatile uint32_t *)0xE0000000UL)
#define ITM_STIM0_8 (*(volatile uint8_t *)0xE0000000UL)
#define ITM_TER (*(volatile uint32_t *)0xE0000E00UL)
#define ITM_TCR (*(volatile uint32_t *)0xE0000E80UL)

/* Used by _write() in syscalls.c */
int __io_putchar(int ch)
{
    /* Send only when the debugger has enabled ITM port 0 */
    if ((ITM_TCR & 1UL) && (ITM_TER & 1UL)) {
        while (ITM_STIM0_32 == 0UL) { }
        ITM_STIM0_8 = (uint8_t)ch;
    }
    return ch;
}