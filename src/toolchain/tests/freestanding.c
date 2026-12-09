#ifndef __myos__
#error GCC was not configured for the MyOS target
#endif

static unsigned long add_values(unsigned long left, unsigned long right)
{
    return left + right;
}

volatile unsigned long result;

__attribute__((noreturn)) void _start(void)
{
    result = add_values(20, 22);
    for (;;)
        __asm__ volatile ("pause" ::: "memory");
}
