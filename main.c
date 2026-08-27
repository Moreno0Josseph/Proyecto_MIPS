#include "mips.h"

#include <stdio.h>

#define T0 8
#define T1 9
#define T2 10
#define T3 11

/*
 * Programa de demostración del simulador segmentado. La secuencia contiene
 * dependencias RAW y ejercita el forwarding y el stall de load-use.
 */
int main(void) {
    MIPS m;
    uint32_t program[] = {
        enc_i(0x08, 0, T0, 15),
        enc_i(0x08, 0, T1, 27),
        enc_r(T0, T1, T2, 0, 0x20),
        enc_i(0x2B, 0, T2, 0),
        enc_i(0x23, 0, T3, 0),
        0, 0, 0,
    };

    mips_init(&m);
    mips_load_program(&m, program, sizeof(program) / sizeof(program[0]));
    mips_run(&m, 16);
    printf("$t0=%u\n$t1=%u\n$t2=%u\n$t3=%u\nMEM[0]=%u\n",
           m.regs[T0], m.regs[T1], m.regs[T2], m.regs[T3], m.dmem[0]);
    return 0;
}
