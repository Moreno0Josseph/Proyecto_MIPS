# Simulador MIPS Pipeline en C

Arquitectura inspirada en Harvard con Instruction Memory y Data Memory separadas.

## 5 funciones/etapas
1. `instruction_fetch()` — IF + PC
2. `instruction_decode()` — ID + lectura de registros
3. `alu_execute()` — EX / ALU / branches / jumps
4. `memory_stage()` — MEM
5. `write_back()` — WB

## ISA
`add`, `sub`, `addi`, `and`, `or`, `nor`, `xor`, `lw`, `sw`, `beq`, `bne`, `j`, `jr`, `nop`.

## Pipeline
Registros intermedios: `IF_ID`, `ID_EX`, `EX_MEM`, `MEM_WB`.
Incluye forwarding básico y detección de load-use con una bubble.

## Compilar
```bash
make
```

## Ejecutar tests
```bash
make test
```

## Test integral
Programa vector:
- `addi $t0,$zero,15`
- `addi $t1,$zero,27`
- `add $t2,$t0,$t1`
- `sw $t2,0($zero)`
- `lw $t3,0($zero)`
- `addi $t3,$t3,-2`

Esperado: `$t0=15`, `$t1=27`, `$t2=42`, `MEM[0]=42`, `$t3=40`.
