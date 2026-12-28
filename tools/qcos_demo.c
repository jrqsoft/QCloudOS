#define _GNU_SOURCE
#include "jrq_motor_tbl.h"
#include "mod_real_qos.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#if defined(__x86_64__) || defined(_M_X64)
#include <x86intrin.h>
static inline uint64_t rdtsc_now(void) { return __rdtsc(); }
#define HAS_RDTSC 1
#else
static inline uint64_t rdtsc_now(void) { return 0; }
#define HAS_RDTSC 0
#endif

typedef long (*rotina_t)(long);

static double elapsed_ns(struct timespec a, struct timespec b) {
    return (double)(b.tv_sec - a.tv_sec) * 1e9 + (double)(b.tv_nsec - a.tv_nsec);
}

static long fn_soma(long a) { return a + a; }
static rotina_t volatile op_tbl[] = {NULL, fn_soma, fn_soma};

static void print_banner(void) {
    struct utsname u;
    uname(&u);
    printf("\n");
    printf("============================================================\n");
    printf("   Q-Cloud OS (QCOS) v0.2 — Interactive Validation Suite\n");
    printf("   Cut the loader tax. Keep the hot path resident.\n");
    printf("============================================================\n");
    printf("Host: %s %s (%s) | PID: %d | UID: %d\n",
           u.sysname, u.release, u.machine, getpid(), (int)getuid());
}

static int demo_policy_tests(void) {
    printf("\n[1] Tabela de Burocracia & Fronteira Linux (root/user)\n");
    printf("------------------------------------------------------------\n");
    printf("sizeof(jq_tbl_hdr_t)   = %zu B\n", sizeof(jq_tbl_hdr_t));
    printf("sizeof(jq_tbl_entry_t) = %zu B (2 por cache-line de 64 B)\n", sizeof(jq_tbl_entry_t));

    unsigned char buf[sizeof(jq_tbl_hdr_t) + 2 * sizeof(jq_tbl_entry_t)];
    jq_tbl_entry_t e[2];
    memset(e, 0, sizeof(e));
    e[0].packed = jq_pack_desc(JQ_TIER_L2 | JQ_FLAG_RESIDENT, 10786);
    e[0].opcode = 1;
    e[1].packed = jq_pack_desc(JQ_TIER_RAM | JQ_FLAG_USER_CTX, 42);
    e[1].opcode = 2;

    jq_tbl_hdr_t h = {
        .magic      = JQ_TBL_MAGIC,
        .version    = JQ_TBL_VERSION,
        .hdr_flags  = 0,
        .entry_cnt  = 2,
        .table_len  = sizeof(buf),
        .checksum64 = jq_fnv1a64(e, sizeof(e))
    };
    memcpy(buf, &h, sizeof(h));
    memcpy(buf + sizeof(h), e, sizeof(e));

    int r_root = jq_validate_tbl_buffer(buf, sizeof(buf), 1);
    int r_user = jq_validate_tbl_buffer(buf, sizeof(buf), 0);
    buf[40] ^= 1;
    int r_corrupt = jq_validate_tbl_buffer(buf, sizeof(buf), 1);

    printf("  - Dominio root (L2 + RESIDENT)         : %s (rc=%d)\n", r_root == 0 ? "PASS" : "FAIL", r_root);
    printf("  - Dominio user tentando L2 + RESIDENT  : %s (rc=%d, -EPERM)\n", r_user == -EPERM ? "PASS" : "FAIL", r_user);
    printf("  - Corrupcao de 1 bit (FNV-1a 64-bit)   : %s (rc=%d, -EILSEQ)\n", r_corrupt == -EILSEQ ? "PASS" : "FAIL", r_corrupt);

    return (r_root == 0 && r_user == -EPERM && r_corrupt == -EILSEQ) ? 0 : 1;
}

static int load_and_run_qos_bytes(const unsigned char *data, size_t data_len,
                                  const char *label, double *out_ns_per_call) {
    if (data_len < 16) return 1;
    uint64_t desc = 0;
    memcpy(&desc, data, 8);
    uint16_t ctrl = jq_get_ctrl(desc);
    uint64_t sz = jq_get_size(desc);
    if (sz == 0 || 8 + sz > data_len || sz > 65536) {
        fprintf(stderr, "erro: descritor .qos invalido\n");
        return 1;
    }

    /* W^X: mmap RW -> copia bytecode -> mprotect RX */
    unsigned char *mem = mmap(NULL, 65536, PROT_READ | PROT_WRITE,
                              MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) { perror("mmap"); return 1; }
    memcpy(mem, data + 8, (size_t)sz);
    if (mprotect(mem, 65536, PROT_READ | PROT_EXEC) != 0) {
        perror("mprotect(RX)");
        munmap(mem, 65536);
        return 1;
    }

    rotina_t volatile fn = (rotina_t)mem;
    long r0 = fn(0);
    long r42 = fn(42);

    struct timespec t0, t1;
    volatile long acc = 0;
    long iters = 1000000;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    uint64_t c0 = rdtsc_now();
    for (long i = 0; i < iters; i++) {
        acc ^= fn(i);
    }
    uint64_t c1 = rdtsc_now();
    clock_gettime(CLOCK_MONOTONIC, &t1);

    double ns = elapsed_ns(t0, t1);
    double per_call = ns / (double)iters;
    if (out_ns_per_call) *out_ns_per_call = per_call;

    printf("  Modulo     : %s\n", label);
    printf("  Descritor  : packed64 ctrl=0x%04x (tier=%u, resident=%u) | code=%llu B\n",
           ctrl, ctrl & 3u, (ctrl & JQ_FLAG_RESIDENT) ? 1u : 0u, (unsigned long long)sz);
    printf("  Protecao   : W^X (mmap RW -> mprotect RX)\n");
    printf("  Execucao   : f(0)=0x%016lx | f(42)=0x%016lx\n",
           (unsigned long)r0, (unsigned long)r42);
    printf("  Desempenho : 1.000.000 chamadas em %.2f ms (%.2f ns/call, %.1f cyc/call)\n",
           ns / 1e6, per_call, HAS_RDTSC ? (double)(c1 - c0) / (double)iters : 0.0);

    munmap(mem, 65536);
    return 0;
}

static int demo_real_qos_module(const char *external_qos) {
    printf("\n[2] Modulo C11 Real (ELF -> elf2qos.py -> .qos -> W^X)\n");
    printf("------------------------------------------------------------\n");
    if (external_qos) {
        FILE *f = fopen(external_qos, "rb");
        if (!f) { perror(external_qos); return 1; }
        fseek(f, 0, SEEK_END);
        long len = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (len <= 0 || len > 1024 * 1024) { fclose(f); return 1; }
        unsigned char *buf = malloc((size_t)len);
        if (!buf || fread(buf, 1, (size_t)len, f) != (size_t)len) {
            free(buf); fclose(f); return 1;
        }
        fclose(f);
        int rc = load_and_run_qos_bytes(buf, (size_t)len, external_qos, NULL);
        free(buf);
        return rc;
    }
    return load_and_run_qos_bytes(k_mod_real_qos, sizeof(k_mod_real_qos),
                                  "embedded mod_real.qos (GCC C11 SplitMix64 + .rodata LUT)",
                                  NULL);
}

static double g_last_fork_us = 0.0;

static int demo_live_benchmark(void) {
    printf("\n[3] Benchmark Comparativo Ao Vivo Neste Hardware\n");
    printf("------------------------------------------------------------\n");

    const char *true_bin = (access("/bin/true", X_OK) == 0) ? "/bin/true" : "/usr/bin/true";
    int fork_n = 150;
    struct rusage ru0, ru1;
    struct timespec t0, t1;

    getrusage(RUSAGE_CHILDREN, &ru0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    uint64_t c0 = rdtsc_now();
    for (int i = 0; i < fork_n; i++) {
        pid_t pid = fork();
        if (pid == 0) {
            char *argv[] = {(char *)true_bin, NULL};
            char *envp[] = {NULL};
            execve(true_bin, argv, envp);
            _exit(127);
        }
        int st = 0;
        waitpid(pid, &st, 0);
    }
    uint64_t c1 = rdtsc_now();
    clock_gettime(CLOCK_MONOTONIC, &t1);
    getrusage(RUSAGE_CHILDREN, &ru1);
    double fork_ns = elapsed_ns(t0, t1) / fork_n;
    double fork_cyc = HAS_RDTSC ? (double)(c1 - c0) / fork_n : 0.0;
    double fork_flt = (double)(ru1.ru_minflt - ru0.ru_minflt) / fork_n;
    g_last_fork_us = fork_ns / 1000.0;

    /* Gera stream de 1.000.000 comandos (17 MB) em /tmp */
    const char *spath = "/tmp/qcos_demo_stream.qos";
    FILE *f = fopen(spath, "wb");
    if (!f) { perror(spath); return 1; }
    uint8_t chunk[17 * 1024];
    long total_cmds = 1000000;
    for (long done = 0; done < total_cmds; ) {
        long batch = (total_cmds - done > 1024) ? 1024 : (total_cmds - done);
        for (long i = 0; i < batch; i++) {
            uint64_t len = 9;
            long arg = done + i;
            uint8_t *dst = chunk + i * 17;
            memcpy(dst, &len, 8);
            dst[8] = 2;
            memcpy(dst + 9, &arg, 8);
        }
        if (fwrite(chunk, 17, (size_t)batch, f) != (size_t)batch) { fclose(f); return 1; }
        done += batch;
    }
    uint64_t zero = 0;
    if (fwrite(&zero, 8, 1, f) != 1) { fclose(f); return 1; }
    fclose(f);

    /* motor mmap zero-copy */
    getrusage(RUSAGE_SELF, &ru0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    c0 = rdtsc_now();
    int fd = open(spath, O_RDONLY);
    struct stat st;
    fstat(fd, &st);
    const uint8_t *base = mmap(NULL, (size_t)st.st_size, PROT_READ,
                               MAP_PRIVATE | MAP_POPULATE, fd, 0);
    const uint8_t *p = base;
    const uint8_t *end = base + st.st_size;
    long execs = 0;
    volatile long acc = 0;
    while (p + 8 <= end) {
        uint64_t len = 0;
        memcpy(&len, p, 8);
        p += 8;
        if (len == 0 || p + len > end) break;
        uint8_t op = p[0];
        long arg = 0;
        memcpy(&arg, p + 1, sizeof(arg));
        if (op < 3 && op_tbl[op]) { acc += op_tbl[op](arg); execs++; }
        p += len;
    }
    munmap((void *)base, (size_t)st.st_size);
    close(fd);
    c1 = rdtsc_now();
    clock_gettime(CLOCK_MONOTONIC, &t1);
    getrusage(RUSAGE_SELF, &ru1);
    double mmap_ms = elapsed_ns(t0, t1) / 1e6;
    double mmap_ns = elapsed_ns(t0, t1) / (double)execs;
    double mmap_cyc = HAS_RDTSC ? (double)(c1 - c0) / (double)execs : 0.0;
    long mmap_flt = ru1.ru_minflt - ru0.ru_minflt;
    unlink(spath);

    /* mod_real.qos W^X */
    double mod_ns = 0.0;
    load_and_run_qos_bytes(k_mod_real_qos, sizeof(k_mod_real_qos),
                           "mod_real.qos (C11 W^X)", &mod_ns);

    printf("\nResumo Comparativo (isolado vs in-process):\n");
    printf("  fork+execve(%s) [isolado] : %8.2f us/op | %9.0f cyc/op | %5.1f minflt/op\n",
           true_bin, fork_ns / 1000.0, fork_cyc, fork_flt);
    printf("  QCOS motor mmap (17 MB)       : %8.2f ns/op | %9.1f cyc/op | %5ld minflt total (%.2f ms p/ 1M)\n",
           mmap_ns, mmap_cyc, mmap_flt, mmap_ms);
    printf("  QCOS mod_real.qos (C11 W^X)   : %8.2f ns/op\n", mod_ns);
    printf("  Fator fork+exec -> motor mmap : %.0fx menos latencia no caminho quente\n",
           fork_ns / mmap_ns);
    return 0;
}

static void demo_fleet_calculator(void) {
    printf("\n[4] Impacto em Frota de Nuvem (Lei de Amdahl)\n");
    printf("------------------------------------------------------------\n");
    double tax_us = (g_last_fork_us > 0.0) ? g_last_fork_us : 891.0;
    printf("Usando imposto de spawn = %.1f us/op (%s):\n",
           tax_us, (g_last_fork_us > 0.0) ? "medido agora nesta maquina" : "referencia bare-metal README");
    printf("  - Micro-tarefa (100 us uteis) : ~%.1f%% de servidores economizados\n",
           100.0 * tax_us / (tax_us + 100.0));
    printf("  - Tarefa curta (1 ms util)    : ~%.1f%% de servidores economizados\n",
           100.0 * tax_us / (tax_us + 1000.0));
    printf("  - Tarefa longa (100 ms uteis) : ~%.1f%% (loader nao e gargalo)\n",
           100.0 * tax_us / (tax_us + 100000.0));

    double ops_per_sec = 100e9 / 86400.0; /* 100 bilhoes/dia */
    double cores_100 = ops_per_sec * (tax_us / 1e6);
    double servers_64 = (cores_100 * 2.0) / 64.0; /* 50% headroom */
    double kw = servers_64 * 0.48;                /* 400W * PUE 1.2 */
    double mwh_yr = kw * 8.76;
    printf("\nEscala 100 bilhoes de disparos curtos/dia (apenas imposto de spawn):\n");
    printf("  - %.0f servidores de 64 cores fora da tomada (com 50%% headroom)\n", servers_64);
    printf("  - ~%.1f kW continuos (~%.0f MWh/ano economizados)\n", kw, mwh_yr);
}

int main(int argc, char **argv) {
    int run_all = 0;
    const char *ext_qos = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--all") == 0) {
            run_all = 1;
        } else if (strcmp(argv[i], "--qos") == 0 && i + 1 < argc) {
            ext_qos = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Uso: %s [--all] [--qos arquivo.qos]\n", argv[0]);
            return 0;
        }
    }

    print_banner();
    if (run_all) {
        int rc = 0;
        rc |= demo_policy_tests();
        rc |= demo_real_qos_module(ext_qos);
        rc |= demo_live_benchmark();
        demo_fleet_calculator();
        return rc;
    }

    for (;;) {
        printf("\nMenu Q-Cloud OS:\n");
        printf("  [1] Testar tabela de burocracia (root/user, FNV-1a)\n");
        printf("  [2] Carregar e executar modulo C11 real (.qos com W^X)\n");
        printf("  [3] Rodar benchmark comparativo ao vivo neste hardware\n");
        printf("  [4] Calcular servidores fora da tomada (Lei de Amdahl)\n");
        printf("  [5] Rodar validacao completa (--all)\n");
        printf("  [0] Sair\n");
        printf("Escolha: ");
        fflush(stdout);

        char line[32];
        if (!fgets(line, sizeof(line), stdin)) break;
        int op = atoi(line);
        if (op == 0) break;
        if (op == 1) demo_policy_tests();
        else if (op == 2) demo_real_qos_module(ext_qos);
        else if (op == 3) demo_live_benchmark();
        else if (op == 4) demo_fleet_calculator();
        else if (op == 5) {
            demo_policy_tests();
            demo_real_qos_module(ext_qos);
            demo_live_benchmark();
            demo_fleet_calculator();
        }
    }
    return 0;
}
