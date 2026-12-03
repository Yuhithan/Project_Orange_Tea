#include "exec/syscall.h"

struct point {
    int x;
    int y;
    int z;
};

volatile struct point first_point = {5, 10, 15};

void _start(void)
{
    static const char message[] = "hello bruh\n";
    ortos_write(1, message, sizeof(message) - 1);
    ortos_exit(first_point.x == 5 ? 0 : 1);
}
