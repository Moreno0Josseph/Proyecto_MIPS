#ifndef MIPS_H
#define MIPS_H
#include <stdint.h>
#include <stddef.h>
#define REG_COUNT 32
#define IMEM_WORDS 256
#define DMEM_WORDS 256

typedef enum { OP_INVALID=0, OP_ADD,OP_SUB,OP_ADDI,OP_AND,OP_OR,OP_NOR,OP_XOR,OP_LW,OP_SW,OP_BEQ,OP_BNE,OP_J,OP_JR,OP_NOP } Op;
typedef struct { uint32_t raw; Op op; uint8_t rs,rt,rd; int16_t imm; uint32_t target; } DecodedInstr;
typedef struct { uint32_t pc,instr; int valid; } IF_ID;
typedef struct { uint32_t pc; DecodedInstr d; uint32_t rs_val,rt_val; int valid; } ID_EX;
typedef struct { uint32_t pc; DecodedInstr d; uint32_t alu_result,rt_val; int branch_taken; uint32_t branch_target; int valid; } EX_MEM;
typedef struct { DecodedInstr d; uint32_t alu_result,mem_data; int valid; } MEM_WB;
typedef struct {
 uint32_t regs[REG_COUNT],pc,imem[IMEM_WORDS],dmem[DMEM_WORDS];
 IF_ID if_id; ID_EX id_ex; EX_MEM ex_mem; MEM_WB mem_wb;
 int halted; uint64_t cycles;
} MIPS;

void mips_init(MIPS*); void mips_load_program(MIPS*,const uint32_t*,size_t);
IF_ID instruction_fetch(MIPS*); ID_EX instruction_decode(MIPS*,IF_ID); EX_MEM alu_execute(MIPS*,ID_EX); MEM_WB memory_stage(MIPS*,EX_MEM); void write_back(MIPS*,MEM_WB);
void mips_step(MIPS*); void mips_run(MIPS*,uint64_t);
DecodedInstr decode_word(uint32_t); uint32_t sign_extend16(int16_t);
uint32_t enc_r(uint8_t,uint8_t,uint8_t,uint8_t,uint8_t); uint32_t enc_i(uint8_t,uint8_t,uint8_t,int16_t); uint32_t enc_j(uint8_t,uint32_t);
#endif
