#ifndef MIPS_H
#define MIPS_H

#include <stddef.h>
#include <stdint.h>

#define REG_COUNT 32
#define IMEM_WORDS 256
#define DMEM_WORDS 256

/* Subconjunto de la ISA reconocido por el decodificador. */
typedef enum {
    OP_INVALID = 0, OP_ADD, OP_SUB, OP_ADDI, OP_AND, OP_OR, OP_NOR,
    OP_XOR, OP_LW, OP_SW, OP_BEQ, OP_BNE, OP_J, OP_JR, OP_NOP
} Op;

typedef struct {
    uint32_t raw;
    Op op;
    uint8_t rs, rt, rd;
    int16_t imm;
    uint32_t target;
} DecodedInstr;

/*
 * Registros entre las cinco etapas. valid diferencia una instrucción real de
 * una burbuja y cada estructura lleva los datos requeridos por la etapa siguiente.
 */
typedef struct { uint32_t pc, instr; int valid; } IF_ID;
typedef struct {
    uint32_t pc;
    DecodedInstr d;
    uint32_t rs_val, rt_val;
    int valid;
} ID_EX;
typedef struct {
    uint32_t pc;
    DecodedInstr d;
    uint32_t alu_result, rt_val;
    int branch_taken;
    uint32_t branch_target;
    int valid;
} EX_MEM;
typedef struct {
    DecodedInstr d;
    uint32_t alu_result, mem_data;
    int valid;
} MEM_WB;

/* Estado arquitectónico y estado interno de la segmentación. */
typedef struct {
    uint32_t regs[REG_COUNT], pc, imem[IMEM_WORDS], dmem[DMEM_WORDS];
    IF_ID if_id;
    ID_EX id_ex;
    EX_MEM ex_mem;
    MEM_WB mem_wb;
    int halted;
    uint64_t cycles;
} MIPS;

void mips_init(MIPS *m);
void mips_load_program(MIPS *m, const uint32_t *program, size_t count);

/* Implementación explícita de IF, ID, EX, MEM y WB. */
IF_ID instruction_fetch(MIPS *m);
ID_EX instruction_decode(MIPS *m, IF_ID in);
EX_MEM alu_execute(MIPS *m, ID_EX in);
MEM_WB memory_stage(MIPS *m, EX_MEM in);
void write_back(MIPS *m, MEM_WB in);

void mips_step(MIPS *m);
void mips_run(MIPS *m, uint64_t cycles);
DecodedInstr decode_word(uint32_t raw);
uint32_t sign_extend16(int16_t value);
uint32_t enc_r(uint8_t rs, uint8_t rt, uint8_t rd, uint8_t sh, uint8_t funct);
uint32_t enc_i(uint8_t op, uint8_t rs, uint8_t rt, int16_t imm);
uint32_t enc_j(uint8_t op, uint32_t target);

#endif
