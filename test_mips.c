#include "mips.h"

#include <assert.h>
#include <stdio.h>

#define T0 8
#define T1 9
#define T2 10
#define T3 11
#define S1 17
#define S2 18
#define RA 31

/* Pruebas unitarias de cada una de las cinco etapas del pipeline. */
static void test_if(void) {
    MIPS m;
    IF_ID out;
    mips_init(&m);
    m.imem[0] = 0x12345678;
    out = instruction_fetch(&m);
    assert(out.valid && out.pc == 0 && out.instr == 0x12345678 && m.pc == 4);
}

static void test_id(void) {
    MIPS m;
    IF_ID in = {0, enc_r(S1, S2, T0, 0, 0x20), 1};
    ID_EX out;
    mips_init(&m);
    m.regs[S1] = 10;
    m.regs[S2] = 20;
    out = instruction_decode(&m, in);
    assert(out.valid && out.d.op == OP_ADD && out.rs_val == 10 &&
           out.rt_val == 20 && out.d.rd == T0);
}

static void test_alu(void) {
    MIPS m;
    ID_EX in = {0};
    mips_init(&m);
    in.valid = 1;
    in.d.rs = 1;
    in.d.rt = 2;
    in.rs_val = 20;
    in.rt_val = 7;
    in.d.op = OP_ADD;
    assert(alu_execute(&m, in).alu_result == 27);
    in.d.op = OP_SUB;
    assert(alu_execute(&m, in).alu_result == 13);
    in.d.op = OP_AND;
    assert(alu_execute(&m, in).alu_result == (20u & 7u));
    in.d.op = OP_OR;
    assert(alu_execute(&m, in).alu_result == (20u | 7u));
    in.d.op = OP_XOR;
    assert(alu_execute(&m, in).alu_result == (20u ^ 7u));
    in.d.op = OP_NOR;
    assert(alu_execute(&m, in).alu_result == ~(20u | 7u));
    in.d.op = OP_ADDI;
    in.d.imm = -5;
    assert(alu_execute(&m, in).alu_result == 15);
}

static void test_mem(void) {
    MIPS m;
    EX_MEM store = {0};
    EX_MEM load = {0};
    mips_init(&m);
    store.valid = 1;
    store.d.op = OP_SW;
    store.alu_result = 16;
    store.rt_val = 42;
    memory_stage(&m, store);
    assert(m.dmem[4] == 42);
    load.valid = 1;
    load.d.op = OP_LW;
    load.alu_result = 16;
    assert(memory_stage(&m, load).mem_data == 42);
}

static void test_wb(void) {
    MIPS m;
    MEM_WB wb = {0};
    mips_init(&m);
    wb.valid = 1;
    wb.d.op = OP_ADD;
    wb.d.rd = T0;
    wb.alu_result = 99;
    write_back(&m, wb);
    assert(m.regs[T0] == 99);
    wb.d.rd = 0;
    wb.alu_result = 55;
    write_back(&m, wb);
    assert(m.regs[0] == 0);
}

/* Verifica que las codificaciones soportadas se reconozcan correctamente. */
static void test_isa(void) {
    assert(decode_word(enc_r(S1, S2, T0, 0, 0x20)).op == OP_ADD);
    assert(decode_word(enc_r(S1, S2, T0, 0, 0x22)).op == OP_SUB);
    assert(decode_word(enc_r(S1, S2, T0, 0, 0x24)).op == OP_AND);
    assert(decode_word(enc_r(S1, S2, T0, 0, 0x25)).op == OP_OR);
    assert(decode_word(enc_r(S1, S2, T0, 0, 0x27)).op == OP_NOR);
    assert(decode_word(enc_r(S1, S2, T0, 0, 0x26)).op == OP_XOR);
    assert(decode_word(enc_r(RA, 0, 0, 0, 0x08)).op == OP_JR);
    assert(decode_word(enc_i(0x08, S1, T0, 5)).op == OP_ADDI);
    assert(decode_word(enc_i(0x23, S1, T0, 0)).op == OP_LW);
    assert(decode_word(enc_i(0x2B, S1, T0, 0)).op == OP_SW);
    assert(decode_word(enc_i(0x04, S1, S2, 2)).op == OP_BEQ);
    assert(decode_word(enc_i(0x05, S1, S2, 2)).op == OP_BNE);
    assert(decode_word(enc_j(0x02, 10)).op == OP_J);
}

/*
 * Integración: recorre el pipeline con dependencias RAW, forwarding, memoria y
 * una burbuja causada por el hazard entre lw y el addi consumidor.
 */
static void test_integral(void) {
    MIPS m;
    uint32_t program[] = {
        enc_i(0x08, 0, T0, 15), enc_i(0x08, 0, T1, 27),
        enc_r(T0, T1, T2, 0, 0x20), enc_i(0x2B, 0, T2, 0),
        enc_i(0x23, 0, T3, 0), enc_i(0x08, T3, T3, -2), 0, 0, 0,
    };
    mips_init(&m);
    mips_load_program(&m, program, sizeof(program) / sizeof(program[0]));
    mips_run(&m, 20);
    assert(m.regs[T0] == 15 && m.regs[T1] == 27 && m.regs[T2] == 42 &&
           m.dmem[0] == 42 && m.regs[T3] == 40 && m.regs[0] == 0);
}

int main(void) {
    test_if();
    test_id();
    test_alu();
    test_mem();
    test_wb();
    test_isa();
    test_integral();
    puts("OK: todos los tests pasaron.");
    return 0;
}
