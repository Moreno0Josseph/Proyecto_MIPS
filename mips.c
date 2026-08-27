#include "mips.h"

#include <string.h>

void mips_init(MIPS *m) {
    memset(m, 0, sizeof(*m));
}

void mips_load_program(MIPS *m, const uint32_t *program, size_t count) {
    if (count > IMEM_WORDS)
        count = IMEM_WORDS;
    memcpy(m->imem, program, count * sizeof(uint32_t));
}

uint32_t sign_extend16(int16_t value) {
    return (uint32_t)(int32_t)value;
}

/* Traduce los formatos binarios R, I y J a una representación común. */
DecodedInstr decode_word(uint32_t raw) {
    DecodedInstr d;
    uint8_t opcode;

    memset(&d, 0, sizeof(d));
    d.raw = raw;
    d.op = OP_INVALID;
    if (raw == 0) {
        d.op = OP_NOP;
        return d;
    }

    opcode = (raw >> 26) & 0x3F;
    d.rs = (raw >> 21) & 0x1F;
    d.rt = (raw >> 16) & 0x1F;
    d.rd = (raw >> 11) & 0x1F;
    d.imm = (int16_t)(raw & 0xFFFF);
    d.target = raw & 0x03FFFFFF;

    if (opcode == 0) {
        switch (raw & 0x3F) {
            case 0x20: d.op = OP_ADD; break;
            case 0x22: d.op = OP_SUB; break;
            case 0x24: d.op = OP_AND; break;
            case 0x25: d.op = OP_OR; break;
            case 0x27: d.op = OP_NOR; break;
            case 0x26: d.op = OP_XOR; break;
            case 0x08: d.op = OP_JR; break;
            default: break;
        }
    } else {
        switch (opcode) {
            case 0x08: d.op = OP_ADDI; break;
            case 0x23: d.op = OP_LW; break;
            case 0x2B: d.op = OP_SW; break;
            case 0x04: d.op = OP_BEQ; break;
            case 0x05: d.op = OP_BNE; break;
            case 0x02: d.op = OP_J; break;
            default: break;
        }
    }
    return d;
}

/* IF: lee la memoria de instrucciones y avanza el PC secuencialmente. */
IF_ID instruction_fetch(MIPS *m) {
    IF_ID out = {0};
    uint32_t index;

    if (m->halted)
        return out;
    if (m->pc & 3u) {
        m->halted = 1;
        return out;
    }
    index = m->pc >> 2;
    if (index >= IMEM_WORDS) {
        m->halted = 1;
        return out;
    }
    out.pc = m->pc;
    out.instr = m->imem[index];
    out.valid = 1;
    m->pc += 4;
    return out;
}

/* ID: decodifica y captura los operandos del banco de registros. */
ID_EX instruction_decode(MIPS *m, IF_ID in) {
    ID_EX out = {0};

    if (!in.valid)
        return out;
    out.pc = in.pc;
    out.d = decode_word(in.instr);
    if (out.d.op == OP_INVALID) {
        m->halted = 1;
        return out;
    }
    out.rs_val = m->regs[out.d.rs];
    out.rt_val = m->regs[out.d.rt];
    out.valid = 1;
    return out;
}

static uint8_t dest_of(Op op, DecodedInstr d) {
    if (op == OP_ADDI || op == OP_LW)
        return d.rt;
    if (op == OP_ADD || op == OP_SUB || op == OP_AND || op == OP_OR ||
        op == OP_NOR || op == OP_XOR)
        return d.rd;
    return 0;
}

static int writes_reg(Op op) {
    return op == OP_ADD || op == OP_SUB || op == OP_ADDI || op == OP_AND ||
        op == OP_OR || op == OP_NOR || op == OP_XOR || op == OP_LW;
}

/*
 * Forwarding para hazards RAW: se prioriza EX/MEM y después MEM/WB. El dato de
 * lw aún no existe en EX/MEM, por lo que ese caso necesita el stall load-use.
 */
static uint32_t fwd(const MIPS *m, uint8_t reg, uint32_t original) {
    if (reg == 0)
        return 0;
    if (m->ex_mem.valid && m->ex_mem.d.op != OP_LW &&
        writes_reg(m->ex_mem.d.op) && dest_of(m->ex_mem.d.op, m->ex_mem.d) == reg)
        return m->ex_mem.alu_result;
    if (m->mem_wb.valid && writes_reg(m->mem_wb.d.op) &&
        dest_of(m->mem_wb.d.op, m->mem_wb.d) == reg)
        return m->mem_wb.d.op == OP_LW ? m->mem_wb.mem_data
                                       : m->mem_wb.alu_result;
    return original;
}

/* EX: aplica forwarding, ejecuta la ALU y resuelve el control del PC. */
EX_MEM alu_execute(MIPS *m, ID_EX in) {
    EX_MEM out = {0};
    uint32_t a, b, imm;

    if (!in.valid)
        return out;
    out.pc = in.pc;
    out.d = in.d;
    out.valid = 1;
    a = fwd(m, in.d.rs, in.rs_val);
    b = fwd(m, in.d.rt, in.rt_val);
    out.rt_val = b;
    imm = sign_extend16(in.d.imm);

    switch (in.d.op) {
        case OP_ADD: out.alu_result = a + b; break;
        case OP_SUB: out.alu_result = a - b; break;
        case OP_ADDI: out.alu_result = a + imm; break;
        case OP_AND: out.alu_result = a & b; break;
        case OP_OR: out.alu_result = a | b; break;
        case OP_NOR: out.alu_result = ~(a | b); break;
        case OP_XOR: out.alu_result = a ^ b; break;
        case OP_LW:
        case OP_SW: out.alu_result = a + imm; break;
        case OP_BEQ:
            out.branch_taken = (a == b);
            out.branch_target = in.pc + 4 + ((uint32_t)((int32_t)in.d.imm << 2));
            break;
        case OP_BNE:
            out.branch_taken = (a != b);
            out.branch_target = in.pc + 4 + ((uint32_t)((int32_t)in.d.imm << 2));
            break;
        case OP_J:
            out.branch_taken = 1;
            out.branch_target = ((in.pc + 4) & 0xF0000000u) | (in.d.target << 2);
            break;
        case OP_JR:
            out.branch_taken = 1;
            out.branch_target = a;
            break;
        case OP_NOP: break;
        default: m->halted = 1; break;
    }
    if (out.branch_taken)
        m->pc = out.branch_target;
    return out;
}

/* MEM: atiende lw/sw y valida alineación y límites de la memoria de datos. */
MEM_WB memory_stage(MIPS *m, EX_MEM in) {
    MEM_WB out = {0};
    uint32_t index;

    if (!in.valid)
        return out;
    out.d = in.d;
    out.alu_result = in.alu_result;
    out.valid = 1;
    if (in.d.op != OP_LW && in.d.op != OP_SW)
        return out;
    if (in.alu_result & 3u) {
        m->halted = 1;
        out.valid = 0;
        return out;
    }
    index = in.alu_result >> 2;
    if (index >= DMEM_WORDS) {
        m->halted = 1;
        out.valid = 0;
        return out;
    }
    if (in.d.op == OP_LW)
        out.mem_data = m->dmem[index];
    else
        m->dmem[index] = in.rt_val;
    return out;
}

/* WB: confirma el resultado en el banco de registros y preserva $zero. */
void write_back(MIPS *m, MEM_WB in) {
    if (!in.valid)
        return;
    if (writes_reg(in.d.op)) {
        uint8_t dest = dest_of(in.d.op, in.d);
        uint32_t value = in.d.op == OP_LW ? in.mem_data : in.alu_result;
        if (dest)
            m->regs[dest] = value;
    }
    m->regs[0] = 0;
}

static int uses_rs(Op op) {
    return op == OP_ADD || op == OP_SUB || op == OP_AND || op == OP_OR ||
           op == OP_NOR || op == OP_XOR || op == OP_ADDI || op == OP_LW ||
           op == OP_SW || op == OP_BEQ || op == OP_BNE || op == OP_JR;
}

static int uses_rt(Op op) {
    return op == OP_ADD || op == OP_SUB || op == OP_AND || op == OP_OR ||
           op == OP_NOR || op == OP_XOR || op == OP_SW || op == OP_BEQ ||
           op == OP_BNE;
}

/* Detecta el hazard entre un lw en ID/EX y su consumidor inmediato en IF/ID. */
static int load_use(const MIPS *m) {
    DecodedInstr next;
    uint8_t dest;

    if (!m->id_ex.valid || m->id_ex.d.op != OP_LW || !m->if_id.valid)
        return 0;
    next = decode_word(m->if_id.instr);
    dest = m->id_ex.d.rt;
    return (uses_rs(next.op) && next.rs == dest) ||
           (uses_rt(next.op) && next.rt == dest);
}

/*
 * Avanza las cinco etapas usando copias de los registros anteriores. Ante un
 * load-use congela IF/ID y el PC e inserta una burbuja inválida en ID/EX; las
 * etapas posteriores continúan drenando con normalidad.
 */
void mips_step(MIPS *m) {
    IF_ID old_if_id, next_if_id;
    ID_EX old_id_ex, next_id_ex;
    EX_MEM old_ex_mem, next_ex_mem;
    MEM_WB old_mem_wb, next_mem_wb;
    int stall;

    if (m->halted)
        return;
    old_if_id = m->if_id;
    old_id_ex = m->id_ex;
    old_ex_mem = m->ex_mem;
    old_mem_wb = m->mem_wb;

    write_back(m, old_mem_wb);
    next_mem_wb = memory_stage(m, old_ex_mem);

    /* Los valores previos siguen visibles mientras se calcula el forwarding. */
    m->ex_mem = old_ex_mem;
    m->mem_wb = old_mem_wb;
    next_ex_mem = alu_execute(m, old_id_ex);
    m->if_id = old_if_id;
    m->id_ex = old_id_ex;

    stall = load_use(m);
    next_id_ex = (ID_EX){0};
    next_if_id = old_if_id;
    if (!stall) {
        next_id_ex = instruction_decode(m, old_if_id);
        next_if_id = instruction_fetch(m);
    }

    m->mem_wb = next_mem_wb;
    m->ex_mem = next_ex_mem;
    m->id_ex = next_id_ex;
    m->if_id = next_if_id;
    m->regs[0] = 0;
    m->cycles++;
}

void mips_run(MIPS *m, uint64_t cycles) {
    uint64_t i;
    for (i = 0; i < cycles && !m->halted; i++)
        mips_step(m);
}

/* Ayudas para construir palabras de instrucción en los tres formatos MIPS. */
uint32_t enc_r(uint8_t rs, uint8_t rt, uint8_t rd, uint8_t sh, uint8_t funct) {
    return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) |
           ((uint32_t)rd << 11) | ((uint32_t)sh << 6) | funct;
}

uint32_t enc_i(uint8_t op, uint8_t rs, uint8_t rt, int16_t imm) {
    return ((uint32_t)op << 26) | ((uint32_t)rs << 21) |
           ((uint32_t)rt << 16) | (uint16_t)imm;
}

uint32_t enc_j(uint8_t op, uint32_t target) {
    return ((uint32_t)op << 26) | (target & 0x03FFFFFFu);
}
