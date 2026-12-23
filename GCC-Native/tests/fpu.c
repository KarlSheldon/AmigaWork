#include <math.h>
#include <stdio.h>
int main(void)
{
    volatile double input = 2.0;
    double result = sqrt(input);
    if (result < 1.4142135 || result > 1.4142136) return 1;
    puts("NATIVE_AMIGA_GCC_FPU_PASSED");
    return 0;
}
