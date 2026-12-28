#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* MOTOR PRINCIPAL: fica residente, descritor da tabela nele.
 * Stream sequencial: [len(8B)][opcode(1B)][argumento(8B)]...
 * len zero encerra. Suporta leitura via fread (padrao) ou --mmap (zero-copy).
 */
enum { OP_ECO = 1, OP_SOMA = 2, OP_PRINTF = 3 };

static long fn_eco(long a) { return a; }
static long fn_soma(long a) { return a + a; }
static long fn_printf(long a) {
    printf("printf do motor: %ld\n", a);
    return 0;
}

typedef long (*fn_t)(long);
static fn_t volatile tabela[] = {NULL, fn_eco, fn_soma, fn_printf};
#define TABELA_LEN (sizeof(tabela) / sizeof(tabela[0]))

static double elapsed_ms(struct timespec t0, struct timespec t1) {
    return (double)(t1.tv_sec - t0.tv_sec) * 1e3 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6;
}

static int run_fread(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        return 1;
    }

    uint64_t len = 0;
    long executados = 0;
    long ultimo = 0;
    unsigned char buf[256];

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    while (fread(&len, 8, 1, f) == 1 && len > 0) {
        if (len < 9 || len > sizeof(buf)) {
            fprintf(stderr, "erro: comando com tamanho invalido (%llu)\n",
                    (unsigned long long)len);
            fclose(f);
            return 1;
        }
        if (fread(buf, 1, (size_t)len, f) != (size_t)len) {
            fprintf(stderr, "erro: EOF inesperado no stream\n");
            fclose(f);
            return 1;
        }
        unsigned char op = buf[0];
        long arg = 0;
        memcpy(&arg, buf + 1, sizeof(arg));
        if (op < TABELA_LEN && tabela[op]) {
            ultimo = tabela[op](arg);
            executados++;
        }
    }
    fclose(f);
    clock_gettime(CLOCK_MONOTONIC, &t1);

    double ms = elapsed_ms(t0, t1);
    printf("[fread] comandos executados: %ld em %.2f ms (%.2f ns/cmd, ultimo=%ld)\n",
           executados, ms, executados ? (ms * 1e6) / (double)executados : 0.0, ultimo);
    return 0;
}

static int run_mmap(const char *path) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        perror(path);
        return 1;
    }
    struct stat st;
    if (fstat(fd, &st) < 0 || st.st_size <= 0) {
        perror("fstat");
        close(fd);
        return 1;
    }

    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);

    const uint8_t *base = mmap(NULL, (size_t)st.st_size, PROT_READ,
                               MAP_PRIVATE | MAP_POPULATE, fd, 0);
    if (base == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    const uint8_t *p = base;
    const uint8_t *end = base + st.st_size;
    long executados = 0;
    long ultimo = 0;

    while (p + 8 <= end) {
        uint64_t len = 0;
        memcpy(&len, p, 8);
        p += 8;
        if (len == 0) {
            break;
        }
        if (len < 9 || p + len > end) {
            fprintf(stderr, "erro: stream truncado ou tamanho invalido\n");
            munmap((void *)base, (size_t)st.st_size);
            close(fd);
            return 1;
        }
        unsigned char op = p[0];
        long arg = 0;
        memcpy(&arg, p + 1, sizeof(arg));
        if (op < TABELA_LEN && tabela[op]) {
            ultimo = tabela[op](arg);
            executados++;
        }
        p += len;
    }

    munmap((void *)base, (size_t)st.st_size);
    close(fd);
    clock_gettime(CLOCK_MONOTONIC, &t1);

    double ms = elapsed_ms(t0, t1);
    double mb = (double)st.st_size / (1024.0 * 1024.0);
    printf("[mmap ] comandos executados: %ld em %.2f ms (%.2f ns/cmd, %.2f GB/s, ultimo=%ld)\n",
           executados, ms, executados ? (ms * 1e6) / (double)executados : 0.0,
           (ms > 0.0) ? (mb / (ms / 1000.0)) / 1024.0 : 0.0, ultimo);
    return 0;
}

int main(int argc, char **argv) {
    int use_mmap = 0;
    const char *path = "comandos.qos";
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--mmap") == 0) {
            use_mmap = 1;
        } else {
            path = argv[i];
        }
    }
    return use_mmap ? run_mmap(path) : run_fread(path);
}
