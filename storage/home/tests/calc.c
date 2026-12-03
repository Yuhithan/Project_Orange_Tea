#include <stdio.h>
// Only For ORT OS 3.4.7.[4]
//calc --- 0.1  Copyright (c) Yuhithan 2026

int main() {
    
  char op;
  double first, second;
  printf("calc> ");
  scanf("%lf" "%c" "%lf", &first, &op, &second);
switch (op) {
    case '+':
        printf("%.1lf + %.1lf = %.1lf", first, second, first + second);
      break;
    case '-':
      printf("%.1lf - %.1lf = %.1lf", first, second, first - second);
      break;
    case '*':
      printf("%.1lf  %.1lf = %.1lf", first, second, first * second);
      break;
    case '/':
      printf("%.1lf / %.1lf = %.1lf", first, second, first / second);
      break;
    // operator doesn't match any case constant
    default:
      printf("operator is not correct '%c' ");
  }

  return 0;

}