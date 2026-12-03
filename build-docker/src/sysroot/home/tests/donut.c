#include <stddef.h>
#include <stdint.h>

#define WIDTH 80
#define HEIGHT 22
#define SIZE (WIDTH * HEIGHT)

static uint64_t ortos_syscall(
    uint64_t number,
    uint64_t argument0,
    uint64_t argument1,
    uint64_t argument2
)
{
    uint64_t result;

    __asm__ volatile (
        "int $0x80"
        : "=a"(result)
        : "a"(number), "D"(argument0), "S"(argument1), "d"(argument2)
        : "rcx", "r11", "memory"
    );
    return result;
}

static uint64_t ortos_write(int fd, const void *buffer, size_t length)
{
    return ortos_syscall(
        2,
        (uint64_t)fd,
        (uint64_t)(uintptr_t)buffer,
        (uint64_t)length
    );
}

static float sinf(float value)
{
    float result;
    __asm__ volatile (
        "flds %1\n\t"
        "fsin\n\t"
        "fstps %0"
        : "=m"(result)
        : "m"(value)
    );
    return result;
}

static float cosf(float value)
{
    float result;
    __asm__ volatile (
        "flds %1\n\t"
        "fcos\n\t"
        "fstps %0"
        : "=m"(result)
        : "m"(value)
    );
    return result;
}

int main(void) {
  float A = 0, B = 0;
  float i, j;
  int k;
  float z[SIZE];
  char b[SIZE];
  char frame[SIZE + 1];
  const char clear[] = "\x1b[2J";
  const char home[] = "\x1b[H";
  ortos_write(1, clear, sizeof(clear) - 1);
  for(;;) {
    for (k = 0; k < SIZE; k++) {
      b[k] = 32;
      z[k] = 0;
    }
    for(j=0; j < 6.28; j += 0.07) {
      for(i=0; i < 6.28; i += 0.02) {
        float c = sinf(i);
        float d = cosf(j);
        float e = sinf(A);
        float f = sinf(j);
        float g = cosf(A);
        float h = d + 2;
        float D = 1 / (c * h * e + f * g + 5);
        float l = cosf(i);
        float m = cosf(B);
        float n = sinf(B);
        float t = c * h * g - f * e;
        int x = 40 + 30 * D * (l * h * m - t * n);
        int y= 12 + 15 * D * (l * h * n + t * m);
        int o = x + 80 * y;
        int N = 8 * ((f * e - c * d * g) * m - c * d * e - f * g - l * d * n);
        if(22 > y && y > 0 && x > 0 && 80 > x && D > z[o]) {
          z[o] = D;
          b[o] = ".,-~:;=!*#$@"[N > 0 ? (N > 11 ? 11 : N) : 0];
        }
      }
    }
    ortos_write(1, home, sizeof(home) - 1);
    for(k = 0; k < SIZE + 1; k++) {
      frame[k] = k % WIDTH ? b[k] : 10;
      A += 0.00004;
      B += 0.00002;
    }
    ortos_write(1, frame, sizeof(frame));
    if (A >= 6.28f)
      A -= 6.28f;
    if (B >= 6.28f)
      B -= 6.28f;
    for (volatile uint64_t wait = 0; wait < 3000000; wait++)
      __asm__ volatile ("pause");
  }
}

__attribute__((naked, noreturn)) void _start(void)
{
    __asm__ volatile (
        "call main\n\t"
        "movl %eax, %edi\n\t"
        "movl $1, %eax\n\t"
        "xorl %esi, %esi\n\t"
        "xorl %edx, %edx\n\t"
        "int $0x80\n\t"
        "1: pause\n\t"
        "jmp 1b"
    );
}