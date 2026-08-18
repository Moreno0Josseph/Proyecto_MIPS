#include "mips.h"
#include <string.h>
#include <stdio.h>

void mips_init(MIPS *m){ memset(m,0,sizeof(*m)); }
void mips_load_program(MIPS *m,const uint32_t *p,size_t n){ if(n>IMEM_WORDS)n=IMEM_WORDS; memcpy(m->imem,p,n*sizeof(uint32_t)); }
uint32_t sign_extend16(int16_t v){ return (uint32_t)(int32_t)v; }

DecodedInstr decode_word(uint32_t raw){
 DecodedInstr d; memset(&d,0,sizeof d); d.raw=raw; d.op=OP_INVALID; if(raw==0){d.op=OP_NOP;return d;}
 uint8_t opcode=(raw>>26)&0x3F; d.rs=(raw>>21)&0x1F; d.rt=(raw>>16)&0x1F; d.rd=(raw>>11)&0x1F; d.imm=(int16_t)(raw&0xFFFF); d.target=raw&0x03FFFFFF;
 if(opcode==0){ uint8_t f=raw&0x3F; switch(f){case 0x20:d.op=OP_ADD;break;case 0x22:d.op=OP_SUB;break;case 0x24:d.op=OP_AND;break;case 0x25:d.op=OP_OR;break;case 0x27:d.op=OP_NOR;break;case 0x26:d.op=OP_XOR;break;case 0x08:d.op=OP_JR;break;default:break;}}
 else switch(opcode){case 0x08:d.op=OP_ADDI;break;case 0x23:d.op=OP_LW;break;case 0x2B:d.op=OP_SW;break;case 0x04:d.op=OP_BEQ;break;case 0x05:d.op=OP_BNE;break;case 0x02:d.op=OP_J;break;default:break;}
 return d;
}

IF_ID instruction_fetch(MIPS *m){
 IF_ID o={0}; if(m->halted)return o; if(m->pc&3u){m->halted=1;return o;} uint32_t i=m->pc>>2; if(i>=IMEM_WORDS){m->halted=1;return o;}
 o.pc=m->pc; o.instr=m->imem[i]; o.valid=1; m->pc+=4; return o;
}

ID_EX instruction_decode(MIPS *m,IF_ID in){
 ID_EX o={0}; if(!in.valid)return o; o.pc=in.pc; o.d=decode_word(in.instr); if(o.d.op==OP_INVALID){m->halted=1;return o;} o.rs_val=m->regs[o.d.rs]; o.rt_val=m->regs[o.d.rt]; o.valid=1; return o;
}

static uint8_t dest_of(Op op,DecodedInstr d){ if(op==OP_ADDI||op==OP_LW)return d.rt; if(op==OP_ADD||op==OP_SUB||op==OP_AND||op==OP_OR||op==OP_NOR||op==OP_XOR)return d.rd; return 0; }
static int writes_reg(Op op){ return op==OP_ADD||op==OP_SUB||op==OP_ADDI||op==OP_AND||op==OP_OR||op==OP_NOR||op==OP_XOR||op==OP_LW; }
static uint32_t fwd(const MIPS *m,uint8_t r,uint32_t orig){
 if(r==0)return 0;
 if(m->ex_mem.valid && m->ex_mem.d.op!=OP_LW && writes_reg(m->ex_mem.d.op) && dest_of(m->ex_mem.d.op,m->ex_mem.d)==r) return m->ex_mem.alu_result;
 if(m->mem_wb.valid && writes_reg(m->mem_wb.d.op) && dest_of(m->mem_wb.d.op,m->mem_wb.d)==r) return m->mem_wb.d.op==OP_LW?m->mem_wb.mem_data:m->mem_wb.alu_result;
 return orig;
}

EX_MEM alu_execute(MIPS *m,ID_EX in){
 EX_MEM o={0}; if(!in.valid)return o; o.pc=in.pc;o.d=in.d;o.valid=1; uint32_t a=fwd(m,in.d.rs,in.rs_val), b=fwd(m,in.d.rt,in.rt_val); o.rt_val=b; uint32_t imm=sign_extend16(in.d.imm);
 switch(in.d.op){
  case OP_ADD:o.alu_result=a+b;break; case OP_SUB:o.alu_result=a-b;break; case OP_ADDI:o.alu_result=a+imm;break;
  case OP_AND:o.alu_result=a&b;break; case OP_OR:o.alu_result=a|b;break; case OP_NOR:o.alu_result=~(a|b);break; case OP_XOR:o.alu_result=a^b;break;
  case OP_LW: case OP_SW:o.alu_result=a+imm;break;
  case OP_BEQ:o.branch_taken=(a==b);o.branch_target=in.pc+4+((uint32_t)((int32_t)in.d.imm<<2));break;
  case OP_BNE:o.branch_taken=(a!=b);o.branch_target=in.pc+4+((uint32_t)((int32_t)in.d.imm<<2));break;
  case OP_J:o.branch_taken=1;o.branch_target=((in.pc+4)&0xF0000000u)|(in.d.target<<2);break;
  case OP_JR:o.branch_taken=1;o.branch_target=a;break; case OP_NOP:break; default:m->halted=1;break; }
 if(o.branch_taken) m->pc=o.branch_target;
 return o;
}

MEM_WB memory_stage(MIPS *m,EX_MEM in){
 MEM_WB o={0}; if(!in.valid)return o; o.d=in.d;o.alu_result=in.alu_result;o.valid=1;
 if(in.d.op==OP_LW||in.d.op==OP_SW){ if(in.alu_result&3u){m->halted=1;o.valid=0;return o;} uint32_t i=in.alu_result>>2; if(i>=DMEM_WORDS){m->halted=1;o.valid=0;return o;} if(in.d.op==OP_LW)o.mem_data=m->dmem[i]; else m->dmem[i]=in.rt_val; }
 return o;
}

void write_back(MIPS *m,MEM_WB in){ if(!in.valid)return; if(writes_reg(in.d.op)){ uint8_t d=dest_of(in.d.op,in.d); uint32_t v=in.d.op==OP_LW?in.mem_data:in.alu_result; if(d)m->regs[d]=v;} m->regs[0]=0; }

static int uses_rs(Op o){return o==OP_ADD||o==OP_SUB||o==OP_AND||o==OP_OR||o==OP_NOR||o==OP_XOR||o==OP_ADDI||o==OP_LW||o==OP_SW||o==OP_BEQ||o==OP_BNE||o==OP_JR;}
static int uses_rt(Op o){return o==OP_ADD||o==OP_SUB||o==OP_AND||o==OP_OR||o==OP_NOR||o==OP_XOR||o==OP_SW||o==OP_BEQ||o==OP_BNE;}
static int load_use(const MIPS*m){ if(!m->id_ex.valid||m->id_ex.d.op!=OP_LW||!m->if_id.valid)return 0; DecodedInstr n=decode_word(m->if_id.instr); uint8_t d=m->id_ex.d.rt; return (uses_rs(n.op)&&n.rs==d)||(uses_rt(n.op)&&n.rt==d); }

void mips_step(MIPS *m){
 if(m->halted) return;
 IF_ID oi=m->if_id; ID_EX od=m->id_ex; EX_MEM oe=m->ex_mem; MEM_WB ow=m->mem_wb;
 write_back(m,ow); MEM_WB nwb=memory_stage(m,oe); m->ex_mem=oe; m->mem_wb=ow; EX_MEM nex=alu_execute(m,od); m->if_id=oi; m->id_ex=od;
 int stall=load_use(m); ID_EX nid={0}; IF_ID nif=oi;
 if(stall){ nid.valid=0; }
 else { nid=instruction_decode(m,oi); nif=instruction_fetch(m); }
 m->mem_wb=nwb; m->ex_mem=nex; m->id_ex=nid; m->if_id=nif; m->regs[0]=0; m->cycles++;
}
void mips_run(MIPS *m,uint64_t n){for(uint64_t i=0;i<n&&!m->halted;i++)mips_step(m);}
uint32_t enc_r(uint8_t rs,uint8_t rt,uint8_t rd,uint8_t sh,uint8_t f){return ((uint32_t)rs<<21)|((uint32_t)rt<<16)|((uint32_t)rd<<11)|((uint32_t)sh<<6)|f;}
uint32_t enc_i(uint8_t op,uint8_t rs,uint8_t rt,int16_t im){return ((uint32_t)op<<26)|((uint32_t)rs<<21)|((uint32_t)rt<<16)|(uint16_t)im;}
uint32_t enc_j(uint8_t op,uint32_t t){return ((uint32_t)op<<26)|(t&0x03FFFFFFu);}
