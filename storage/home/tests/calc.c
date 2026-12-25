#include <stdio.h>
#include <math.h>
// Only For ORT OS 3.4.7.[4]
//calc --- 0.1  Copyright (c) Yuhithan 2026

int main(void)
{
    char op;
    double first;
    double second;

    printf("calc> ");
    fflush(stdout);
    if (scanf("%lf %c %lf", &first, &op, &second) != 3) {
        printf("Invalid input\n");
        return 1;
    }

    switch (op) {
    case '+':
        printf("%.1lf + %.1lf = %.1lf\n", first, second, first + second);
        break;
    case '-':
        printf("%.1lf - %.1lf = %.1lf\n", first, second, first - second);
        break;
    case '*':
        printf("%.1lf * %.1lf = %.1lf\n", first, second, first * second);
        break;
    case '/':
        if (second == 0.0) {
            printf("Division by zero\n");
            return 1;
        }
        printf("%.1lf / %.1lf = %.1lf\n", first, second, first / second);
        break;
    default:
        printf("Operator is not correct '%c'\n", op);
        return 1;
    }
    return 0;
}