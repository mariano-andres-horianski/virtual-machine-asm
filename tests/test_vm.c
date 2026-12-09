#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../maquina.h"

extern char version;

static void reset_vm(uint32_t registros[REG], infoSegmento tabla[ENT], uint8_t memoria[MEM]) {
    memset(registros, 0, sizeof(uint32_t) * REG);
    memset(tabla, 0, sizeof(infoSegmento) * ENT);
    memset(memoria, 0, MEM);
    imagenVMI = 0;
    nombreArchivo2 = NULL;
    version = 1;
}

static uint32_t read_u32_be(const uint8_t *mem, uint32_t addr) {
    return ((uint32_t)mem[addr] << 24) |
           ((uint32_t)mem[addr + 1] << 16) |
           ((uint32_t)mem[addr + 2] << 8) |
           ((uint32_t)mem[addr + 3]);
}

static void test_address_translation_and_bounds(void) {
    uint32_t registros[REG];
    infoSegmento tabla[ENT];
    uint8_t memoria[MEM];
    reset_vm(registros, tabla, memoria);

    inicioTablaSegmento(tabla, 0x0100);
    inicioRegistro(registros);

    /* Valid logical address: DS (seg 1) + offset 0x0010 -> physical 0x0110 */
    registros[LAR] = registros[DS] | 0x0010;
    calcDirFisica(tabla, registros, 4);
    assert(registros[MAR] == 0x0110);
    assert(registros[IP] != 0xFFFFFFFF);

    /* Out-of-bounds offset past end of DS -> segmentation fault (IP = 0xFFFFFFFF) */
    registros[LAR] = registros[DS] | (uint32_t)(tabla[1].tamanio - 2);
    calcDirFisica(tabla, registros, 4);
    assert(registros[IP] == 0xFFFFFFFF);

    /* Invalid segment index (>= ENT) -> segmentation fault without OOB table read */
    registros[IP] = 0;
    registros[LAR] = 0xFFFF0000;
    calcDirFisica(tabla, registros, 4);
    assert(registros[IP] == 0xFFFFFFFF);

    printf("[PASS] test_address_translation_and_bounds\n");
}

static void test_mv1_loop_and_memory(void) {
    uint32_t registros[REG];
    infoSegmento tabla[ENT];
    uint8_t memoria[MEM];
    reset_vm(registros, tabla, memoria);

    /*
     * Compute 1 + 2 + 3 + 4 + 5 = 15, store in [DS+0], STOP.
     */
    const uint8_t code[] = {
        0x90, 0x00, 0x00, 0x0A,       /* 0x00: MOV EAX, 0      */
        0x90, 0x00, 0x05, 0x0B,       /* 0x04: MOV EBX, 5      */
        0x51, 0x0B, 0x0A,             /* 0x08: ADD EAX, EBX    */
        0x92, 0x00, 0x01, 0x0B,       /* 0x0B: SUB EBX, 1      */
        0x95, 0x00, 0x00, 0x0B,       /* 0x0F: CMP EBX, 0      */
        0x85, 0x00, 0x08,             /* 0x13: JNZ 0x08        */
        0x70, 0x0A, 0x1B, 0x00, 0x00, /* 0x16: MOV [DS+0], EAX */
        0x0F                          /* 0x1B: STOP            */
    };

    memcpy(memoria, code, sizeof(code));
    inicioTablaSegmento(tabla, (uint16_t)sizeof(code));
    inicioRegistro(registros);

    ejecucion(registros, tabla, memoria, 0, 0);

    assert(registros[EAX] == 15);
    assert(registros[EBX] == 0);
    assert(read_u32_be(memoria, tabla[1].base) == 15);
    assert(registros[IP] == 0xFFFFFFFF);

    printf("[PASS] test_mv1_loop_and_memory\n");
}

static void test_div_and_divide_by_zero(void) {
    uint32_t registros[REG];
    infoSegmento tabla[ENT];
    uint8_t memoria[MEM];
    reset_vm(registros, tabla, memoria);

    /* 17 / 5 -> quotient 3 in EAX, remainder 2 in AC */
    const uint8_t div_ok[] = {
        0x90, 0x00, 0x11, 0x0A, /* MOV EAX, 17 */
        0x94, 0x00, 0x05, 0x0A, /* DIV EAX, 5  */
        0x0F                    /* STOP        */
    };

    memcpy(memoria, div_ok, sizeof(div_ok));
    inicioTablaSegmento(tabla, (uint16_t)sizeof(div_ok));
    inicioRegistro(registros);

    ejecucion(registros, tabla, memoria, 0, 0);

    assert(registros[EAX] == 3);
    assert(registros[AC] == 2);
    assert(registros[IP] == 0xFFFFFFFF);

    /* Division by zero halts execution cleanly */
    reset_vm(registros, tabla, memoria);
    const uint8_t div_zero[] = {
        0x90, 0x00, 0x0A, 0x0A, /* MOV EAX, 10 */
        0x94, 0x00, 0x00, 0x0A, /* DIV EAX, 0  */
        0x90, 0x00, 0x63, 0x0B, /* MOV EBX, 99 (must not execute) */
        0x0F
    };

    memcpy(memoria, div_zero, sizeof(div_zero));
    inicioTablaSegmento(tabla, (uint16_t)sizeof(div_zero));
    inicioRegistro(registros);

    ejecucion(registros, tabla, memoria, 0, 0);

    assert(registros[EBX] == 0);
    assert(registros[IP] == 0xFFFFFFFF);

    printf("[PASS] test_div_and_divide_by_zero\n");
}

static void test_mv2_stack_and_subroutine_call(void) {
    uint32_t registros[REG];
    infoSegmento tabla[ENT];
    uint8_t memoria[MEM];
    reset_vm(registros, tabla, memoria);
    version = 2;

    /*
     * MV2 program using CALL, PUSH, POP, and RET (including returning from main via initial stack sentinel):
     *   0x00: MOV EAX, 21      (90 00 15 0A)
     *   0x04: CALL double_eax  (8D 00 08)     -> calls offset 0x08
     *   0x07: RET              (0E)           -> pops 0xFFFFFFFF sentinel pushed by inicializar_stack
     *   0x08: ADD EAX, EAX     (51 0A 0A)     -> EAX = 42
     *   0x0B: RET              (0E)           -> returns to 0x07
     */
    const uint8_t code[] = {
        0x90, 0x00, 0x15, 0x0A, /* 0x00: MOV EAX, 21 */
        0x8D, 0x00, 0x08,       /* 0x04: CALL 0x08   */
        0x0E,                   /* 0x07: RET (exit)  */
        0x51, 0x0A, 0x0A,       /* 0x08: ADD EAX,EAX */
        0x0E                    /* 0x0B: RET         */
    };

    memcpy(memoria, code, sizeof(code));
    tabla[0].base = 0x0000;
    tabla[0].tamanio = (uint16_t)sizeof(code); /* CS */
    tabla[1].base = 0x0100;
    tabla[1].tamanio = 0x0100;                /* DS */
    tabla[2].base = 0x0200;
    tabla[2].tamanio = 0x0100;                /* SS */

    registros[CS] = 0x00000000;
    registros[DS] = 0x00010000;
    registros[SS] = 0x00020000;
    registros[ES] = 0xFFFFFFFF;
    registros[KS] = 0xFFFFFFFF;
    registros[PS] = 0xFFFFFFFF;
    registros[IP] = registros[CS];
    registros[SP] = registros[SS] + tabla[2].tamanio;

    ejecucion(registros, tabla, memoria, 0, 0);

    assert(registros[EAX] == 42);
    assert(registros[IP] == 0xFFFFFFFF);

    printf("[PASS] test_mv2_stack_and_subroutine_call\n");
}

static void test_vmx_v1_loader_example(void) {
    uint32_t registros[REG];
    infoSegmento tabla[ENT];
    uint8_t memoria[MEM];
    uint8_t num_segmentos = 0;
    int resultado = 0;
    reset_vm(registros, tabla, memoria);

    leerEncabezado("examples/sum_demo.vmx", registros, tabla, memoria, &resultado, &num_segmentos, 0);
    assert(resultado == 1);
    assert(tabla[0].base == 0);
    assert(tabla[0].tamanio == 46);

    ejecucion(registros, tabla, memoria, 0, 0);

    assert(read_u32_be(memoria, tabla[1].base) == 15);
    assert(registros[IP] == 0xFFFFFFFF);

    printf("[PASS] test_vmx_v1_loader_example\n");
}

int main(void) {
    test_address_translation_and_bounds();
    test_mv1_loop_and_memory();
    test_div_and_divide_by_zero();
    test_mv2_stack_and_subroutine_call();
    test_vmx_v1_loader_example();
    printf("All 5 VM tests passed.\n");
    return 0;
}
