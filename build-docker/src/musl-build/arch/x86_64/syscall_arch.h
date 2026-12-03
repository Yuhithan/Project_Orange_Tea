#define __SYSCALL_LL_E(x) (x)
#define __SYSCALL_LL_O(x) (x)

static __inline long __syscall0(long number)
{
    unsigned long result;
    __asm__ __volatile__ (
        "int $0x80"
        : "=a"(result)
        : "a"(number)
        : "rcx", "r11", "memory", "cc"
    );
    return (long)result;
}

static __inline long __syscall1(long number, long argument0)
{
    unsigned long result;
    __asm__ __volatile__ (
        "int $0x80"
        : "=a"(result)
        : "a"(number), "D"(argument0)
        : "rcx", "r11", "memory", "cc"
    );
    return (long)result;
}

static __inline long __syscall2(
    long number,
    long argument0,
    long argument1
)
{
    unsigned long result;
    __asm__ __volatile__ (
        "int $0x80"
        : "=a"(result)
        : "a"(number), "D"(argument0), "S"(argument1)
        : "rcx", "r11", "memory", "cc"
    );
    return (long)result;
}

static __inline long __syscall3(
    long number,
    long argument0,
    long argument1,
    long argument2
)
{
    unsigned long result;
    __asm__ __volatile__ (
        "int $0x80"
        : "=a"(result)
        : "a"(number), "D"(argument0), "S"(argument1), "d"(argument2)
        : "rcx", "r11", "memory", "cc"
    );
    return (long)result;
}

static __inline long __syscall4(
    long number,
    long argument0,
    long argument1,
    long argument2,
    long argument3
)
{
    unsigned long result;
    register long arg3 __asm__("r10") = argument3;
    __asm__ __volatile__ (
        "int $0x80"
        : "=a"(result)
        : "a"(number), "D"(argument0), "S"(argument1), "d"(argument2),
          "r"(arg3)
        : "rcx", "r11", "memory", "cc"
    );
    return (long)result;
}

static __inline long __syscall5(
    long number,
    long argument0,
    long argument1,
    long argument2,
    long argument3,
    long argument4
)
{
    unsigned long result;
    register long arg3 __asm__("r10") = argument3;
    register long arg4 __asm__("r8") = argument4;
    __asm__ __volatile__ (
        "int $0x80"
        : "=a"(result)
        : "a"(number), "D"(argument0), "S"(argument1), "d"(argument2),
          "r"(arg3), "r"(arg4)
        : "rcx", "r11", "memory", "cc"
    );
    return (long)result;
}

static __inline long __syscall6(
    long number,
    long argument0,
    long argument1,
    long argument2,
    long argument3,
    long argument4,
    long argument5
)
{
    unsigned long result;
    register long arg3 __asm__("r10") = argument3;
    register long arg4 __asm__("r8") = argument4;
    register long arg5 __asm__("r9") = argument5;
    __asm__ __volatile__ (
        "int $0x80"
        : "=a"(result)
        : "a"(number), "D"(argument0), "S"(argument1), "d"(argument2),
          "r"(arg3), "r"(arg4), "r"(arg5)
        : "rcx", "r11", "memory", "cc"
    );
    return (long)result;
}

#define IPC_64 0
