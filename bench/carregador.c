#define _GNU_SOURCE
#include "jrq_motor_tbl.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>

typedef long (*rotina_t)(long);

#define MAX_ROTINAS 64
#define ARENA_BYTES (256 * 1024)

static size_t align16(size_t n) {
    return (n + 15u) & ~(size_t)15u;
}

int main(int argc, char **argv) {
    const char *path = (argc > 1) ? argv[1] : "sistema.qos";
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        return 1;
    }

    /* W^X: primeiro mapeia somente RW, carrega as rotinas, depois trava em RX */
    unsigned char *mem = mmap(NULL, ARENA_BYTES, PROT_READ | PROT_WRITE,
                              MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) {
        perror("mmap");
        fclose(f);
        return 1;
    }

    rotina_t tabela[MAX_ROTINAS];
    uint16_t ctrls[MAX_ROTINAS];
    uint64_t sizes[MAX_ROTINAS];
    int n = 0;
    size_t used = 0;
    uint64_t desc = 0;

    while (fread(&desc, 8, 1, f) == 1 && desc != 0) {
        uint16_t ctrl = jq_get_ctrl(desc);
        uint64_t sz = jq_get_size(desc);
        if (sz == 0) {
            /* Compatibilidade retroativa com formato v0.1 [len puro] */
            sz = desc;
            ctrl = 0;
        }
        size_t padded = align16((size_t)sz);
        if (n >= MAX_ROTINAS || sz > ARENA_BYTES || used + padded > ARENA_BYTES) {
            fprintf(stderr, "erro: rotina %d excede arena (%llu bytes)\n",
                    n, (unsigned long long)sz);
            munmap(mem, ARENA_BYTES);
            fclose(f);
            return 1;
        }
        if (fread(mem + used, 1, (size_t)sz, f) != (size_t)sz) {
            fprintf(stderr, "erro: EOF inesperado lendo rotina %d\n", n);
            munmap(mem, ARENA_BYTES);
            fclose(f);
            return 1;
        }
        tabela[n] = (rotina_t)(mem + used);
        ctrls[n] = ctrl;
        sizes[n] = sz;
        used += padded;
        n++;
    }
    fclose(f);

    if (n == 0) {
        fprintf(stderr, "nenhuma rotina carregada de %s\n", path);
        munmap(mem, ARENA_BYTES);
        return 1;
    }

    if (mprotect(mem, ARENA_BYTES, PROT_READ | PROT_EXEC) != 0) {
        perror("mprotect(RX)");
        munmap(mem, ARENA_BYTES);
        return 1;
    }

    printf("carregador W^X (%s): %d rotina(s) residente(s) [RW -> RX]\n", path, n);
    for (int i = 0; i < n; i++) {
        long r = tabela[i](i == 0 ? 41 : 41);
        printf("  rotina[%d]: size=%llu B ctrl=0x%04x -> f(41) = %ld\n",
               i, (unsigned long long)sizes[i], ctrls[i], r);
    }

    int target = (n > 1) ? 1 : 0;
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    long soma = 0;
    for (long i = 0; i < 1000000; i++) {
        soma += tabela[target](i);
    }
    clock_gettime(CLOCK_MONOTONIC, &b);
    double ms = (double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) / 1e6;
    printf("1 milhao de chamadas em rotina[%d]: %.2f ms (%.2f ns/call, soma=%ld)\n",
           target, ms, (ms * 1e6) / 1000000.0, soma);

    munmap(mem, ARENA_BYTES);
    return 0;
}
