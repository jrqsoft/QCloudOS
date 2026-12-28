#define _GNU_SOURCE
#include "jrq_motor_tbl.h"

#include <dlfcn.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#if defined(__x86_64__) || defined(_M_X64)
#include <x86intrin.h>
static inline uint64_t read_cycles(void) { return __rdtsc(); }
#define HAS_RDTSC 1
#else
static inline uint64_t read_cycles(void) { return 0; }
#define HAS_RDTSC 0
#endif

typedef long (*fn_t)(long);

static double elapsed_ns(struct timespec a, struct timespec b) {
    return (double)(b.tv_sec - a.tv_sec) * 1e9 + (double)(b.tv_nsec - a.tv_nsec);
}

static long fn_eco(long a) { return a; }
static long fn_soma(long a) { return a + a; }
static long fn_nop(long a) { return a; }
static fn_t volatile tabela_v[] = {NULL, fn_eco, fn_soma, fn_nop};

static const char *find_true_bin(void) {
    if (access("/bin/true", X_OK) == 0) return "/bin/true";
    if (access("/usr/bin/true", X_OK) == 0) return "/usr/bin/true";
    return "/bin/true";
}

static int ensure_stream_file(const char *path, long count) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    uint8_t chunk[17 * 1024];
    long rem = count;
    long idx = 0;
    while (rem > 0) {
        long batch = (rem > 1024) ? 1024 : rem;
        for (long i = 0; i < batch; i++) {
            uint64_t len = 9;
            uint8_t op = 2;
            long arg = idx++;
            uint8_t *dst = chunk + i * 17;
            memcpy(dst, &len, 8);
            dst[8] = op;
            memcpy(dst + 9, &arg, 8);
        }
        if (fwrite(chunk, 17, (size_t)batch, f) != (size_t)batch) {
            fclose(f);
            return -1;
        }
        rem -= batch;
    }
    uint64_t zero = 0;
    if (fwrite(&zero, 8, 1, f) != 1) {
        fclose(f);
        return -1;
    }
    fclose(f);
    return 0;
}

typedef struct {
    double ns_per_op;
    double cyc_per_op;
    double minflt_per_op;
    long total_minflt;
    long total_csw;
    double total_ms;
    long ops;
} bench_res_t;

static bench_res_t bench_fork_exec(int n) {
    const char *bin = find_true_bin();
    struct rusage ru0, ru1;
    struct timespec t0, t1;
    getrusage(RUSAGE_CHILDREN, &ru0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    uint64_t c0 = read_cycles();
    for (int i = 0; i < n; i++) {
        pid_t pid = fork();
        if (pid == 0) {
            char *argv[] = {(char *)bin, NULL};
            char *envp[] = {NULL};
            execve(bin, argv, envp);
            _exit(127);
        }
        int status = 0;
        waitpid(pid, &status, 0);
    }
    uint64_t c1 = read_cycles();
    clock_gettime(CLOCK_MONOTONIC, &t1);
    getrusage(RUSAGE_CHILDREN, &ru1);

    double ns = elapsed_ns(t0, t1);
    long minflt = ru1.ru_minflt - ru0.ru_minflt;
    long csw = (ru1.ru_nvcsw - ru0.ru_nvcsw) + (ru1.ru_nivcsw - ru0.ru_nivcsw);
    return (bench_res_t){
        .ns_per_op = ns / n,
        .cyc_per_op = HAS_RDTSC ? (double)(c1 - c0) / n : 0.0,
        .minflt_per_op = (double)minflt / n,
        .total_minflt = minflt,
        .total_csw = csw,
        .total_ms = ns / 1e6,
        .ops = n
    };
}

static int bench_dlopen(int n, const char *so_path, bench_res_t *out) {
    if (!so_path || access(so_path, R_OK) != 0) return -1;
    struct rusage ru0, ru1;
    struct timespec t0, t1;
    volatile long acc = 0;
    getrusage(RUSAGE_SELF, &ru0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    uint64_t c0 = read_cycles();
    for (int i = 0; i < n; i++) {
        void *h = dlopen(so_path, RTLD_NOW | RTLD_LOCAL);
        if (!h) return -1;
        fn_t fn = (fn_t)dlsym(h, "op_soma");
        if (!fn) { dlclose(h); return -1; }
        acc += fn(i);
        dlclose(h);
    }
    uint64_t c1 = read_cycles();
    clock_gettime(CLOCK_MONOTONIC, &t1);
    getrusage(RUSAGE_SELF, &ru1);

    double ns = elapsed_ns(t0, t1);
    long minflt = ru1.ru_minflt - ru0.ru_minflt;
    long csw = (ru1.ru_nvcsw - ru0.ru_nvcsw) + (ru1.ru_nivcsw - ru0.ru_nivcsw);
    *out = (bench_res_t){
        .ns_per_op = ns / n,
        .cyc_per_op = HAS_RDTSC ? (double)(c1 - c0) / n : 0.0,
        .minflt_per_op = (double)minflt / n,
        .total_minflt = minflt,
        .total_csw = csw,
        .total_ms = ns / 1e6,
        .ops = n
    };
    return 0;
}

static bench_res_t bench_motor_fread(const char *path) {
    struct rusage ru0, ru1;
    struct timespec t0, t1;
    getrusage(RUSAGE_SELF, &ru0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    uint64_t c0 = read_cycles();

    FILE *f = fopen(path, "rb");
    uint64_t len = 0;
    unsigned char buf[64];
    long executados = 0;
    volatile long acc = 0;
    while (f && fread(&len, 8, 1, f) == 1 && len > 0) {
        if (len > sizeof(buf) || fread(buf, 1, (size_t)len, f) != (size_t)len) break;
        uint8_t op = buf[0];
        long arg = 0;
        memcpy(&arg, buf + 1, sizeof(arg));
        if (op < 4 && tabela_v[op]) {
            acc += tabela_v[op](arg);
            executados++;
        }
    }
    if (f) fclose(f);

    uint64_t c1 = read_cycles();
    clock_gettime(CLOCK_MONOTONIC, &t1);
    getrusage(RUSAGE_SELF, &ru1);

    double ns = elapsed_ns(t0, t1);
    long minflt = ru1.ru_minflt - ru0.ru_minflt;
    long csw = (ru1.ru_nvcsw - ru0.ru_nvcsw) + (ru1.ru_nivcsw - ru0.ru_nivcsw);
    return (bench_res_t){
        .ns_per_op = executados ? ns / executados : 0.0,
        .cyc_per_op = (HAS_RDTSC && executados) ? (double)(c1 - c0) / executados : 0.0,
        .minflt_per_op = executados ? (double)minflt / executados : 0.0,
        .total_minflt = minflt,
        .total_csw = csw,
        .total_ms = ns / 1e6,
        .ops = executados
    };
}

static bench_res_t bench_motor_mmap(const char *path) {
    struct rusage ru0, ru1;
    struct timespec t0, t1;
    getrusage(RUSAGE_SELF, &ru0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    uint64_t c0 = read_cycles();

    int fd = open(path, O_RDONLY);
    struct stat st;
    fstat(fd, &st);
    const uint8_t *base = mmap(NULL, (size_t)st.st_size, PROT_READ,
                               MAP_PRIVATE | MAP_POPULATE, fd, 0);
    const uint8_t *p = base;
    const uint8_t *end = base + st.st_size;
    long executados = 0;
    volatile long acc = 0;
    while (p + 8 <= end) {
        uint64_t len = 0;
        memcpy(&len, p, 8);
        p += 8;
        if (len == 0 || p + len > end) break;
        uint8_t op = p[0];
        long arg = 0;
        memcpy(&arg, p + 1, sizeof(arg));
        if (op < 4 && tabela_v[op]) {
            acc += tabela_v[op](arg);
            executados++;
        }
        p += len;
    }
    munmap((void *)base, (size_t)st.st_size);
    close(fd);

    uint64_t c1 = read_cycles();
    clock_gettime(CLOCK_MONOTONIC, &t1);
    getrusage(RUSAGE_SELF, &ru1);

    double ns = elapsed_ns(t0, t1);
    long minflt = ru1.ru_minflt - ru0.ru_minflt;
    long csw = (ru1.ru_nvcsw - ru0.ru_nvcsw) + (ru1.ru_nivcsw - ru0.ru_nivcsw);
    return (bench_res_t){
        .ns_per_op = executados ? ns / executados : 0.0,
        .cyc_per_op = (HAS_RDTSC && executados) ? (double)(c1 - c0) / executados : 0.0,
        .minflt_per_op = executados ? (double)minflt / executados : 0.0,
        .total_minflt = minflt,
        .total_csw = csw,
        .total_ms = ns / 1e6,
        .ops = executados
    };
}

static bench_res_t bench_resident_wx(long n) {
    static const unsigned char r2[] = {0x8D, 0x47, 0x01, 0xC3};
    unsigned char *mem = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                              MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    memcpy(mem, r2, sizeof(r2));
    mprotect(mem, 4096, PROT_READ | PROT_EXEC);
    fn_t volatile fn = (fn_t)mem;

    struct rusage ru0, ru1;
    struct timespec t0, t1;
    volatile long soma = 0;
    getrusage(RUSAGE_SELF, &ru0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    uint64_t c0 = read_cycles();
    for (long i = 0; i < n; i++) {
        soma += fn(i);
    }
    uint64_t c1 = read_cycles();
    clock_gettime(CLOCK_MONOTONIC, &t1);
    getrusage(RUSAGE_SELF, &ru1);

    double ns = elapsed_ns(t0, t1);
    long minflt = ru1.ru_minflt - ru0.ru_minflt;
    long csw = (ru1.ru_nvcsw - ru0.ru_nvcsw) + (ru1.ru_nivcsw - ru0.ru_nivcsw);
    munmap(mem, 4096);
    return (bench_res_t){
        .ns_per_op = ns / n,
        .cyc_per_op = HAS_RDTSC ? (double)(c1 - c0) / n : 0.0,
        .minflt_per_op = (double)minflt / n,
        .total_minflt = minflt,
        .total_csw = csw,
        .total_ms = ns / 1e6,
        .ops = n
    };
}

static int bench_qos_module(const char *qos_path, long n, bench_res_t *out, long *sample_ret) {
    if (!qos_path || access(qos_path, R_OK) != 0) return -1;
    FILE *f = fopen(qos_path, "rb");
    if (!f) return -1;
    uint64_t desc = 0;
    if (fread(&desc, 8, 1, f) != 1 || desc == 0) { fclose(f); return -1; }
    uint64_t sz = jq_get_size(desc);
    if (sz == 0 || sz > 65536) { fclose(f); return -1; }
    unsigned char *mem = mmap(NULL, 65536, PROT_READ | PROT_WRITE,
                              MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) { fclose(f); return -1; }
    if (fread(mem, 1, (size_t)sz, f) != (size_t)sz) {
        munmap(mem, 65536);
        fclose(f);
        return -1;
    }
    fclose(f);
    if (mprotect(mem, 65536, PROT_READ | PROT_EXEC) != 0) {
        munmap(mem, 65536);
        return -1;
    }

    fn_t volatile fn = (fn_t)mem;
    *sample_ret = fn(42);

    struct rusage ru0, ru1;
    struct timespec t0, t1;
    volatile long acc = 0;
    getrusage(RUSAGE_SELF, &ru0);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    uint64_t c0 = read_cycles();
    for (long i = 0; i < n; i++) {
        acc ^= fn(i);
    }
    uint64_t c1 = read_cycles();
    clock_gettime(CLOCK_MONOTONIC, &t1);
    getrusage(RUSAGE_SELF, &ru1);

    double ns = elapsed_ns(t0, t1);
    long minflt = ru1.ru_minflt - ru0.ru_minflt;
    long csw = (ru1.ru_nvcsw - ru0.ru_nvcsw) + (ru1.ru_nivcsw - ru0.ru_nivcsw);
    munmap(mem, 65536);
    *out = (bench_res_t){
        .ns_per_op = ns / n,
        .cyc_per_op = HAS_RDTSC ? (double)(c1 - c0) / n : 0.0,
        .minflt_per_op = (double)minflt / n,
        .total_minflt = minflt,
        .total_csw = csw,
        .total_ms = ns / 1e6,
        .ops = n
    };
    return 0;
}

static void print_row(const char *name, const char *boundary, bench_res_t r) {
    char lat[32];
    if (r.ns_per_op >= 1000.0) {
        snprintf(lat, sizeof(lat), "%.2f us", r.ns_per_op / 1000.0);
    } else {
        snprintf(lat, sizeof(lat), "%.2f ns", r.ns_per_op);
    }
    printf("| %-28s | %-16s | %11s | %10.1f | %9.4f | %8.2f ms |\n",
           name, boundary, lat, r.cyc_per_op, r.minflt_per_op, r.total_ms);
}

int main(int argc, char **argv) {
    int fork_n = 300;
    int dlopen_n = 1000;
    long stream_n = 1000000;
    const char *so_path = "build/libop.so";
    const char *qos_path = "build/mod_real.qos";

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--quick") == 0) {
            fork_n = 100;
            dlopen_n = 500;
        } else if (strcmp(argv[i], "--so") == 0 && i + 1 < argc) {
            so_path = argv[++i];
        } else if (strcmp(argv[i], "--qos") == 0 && i + 1 < argc) {
            qos_path = argv[++i];
        }
    }

    const char *stream_path = "/tmp/qcos_bench_stream.qos";
    if (ensure_stream_file(stream_path, stream_n) != 0) {
        perror("ensure_stream_file");
        return 1;
    }

    printf("\n=== Q-Cloud OS (QCOS) — Standardized Benchmark Suite ===\n");
    printf("| %-28s | %-16s | %11s | %10s | %9s | %11s |\n",
           "Mechanism", "Boundary", "Time / op", "Cycles/op", "MinFlt/op", "Total Time");
    printf("|------------------------------|------------------|-------------|------------|-----------|-------------|\n");

    bench_res_t r_fork = bench_fork_exec(fork_n);
    print_row("fork + execve(/bin/true)", "isolated proc", r_fork);

    bench_res_t r_dl;
    int has_dl = (bench_dlopen(dlopen_n, so_path, &r_dl) == 0);
    if (has_dl) {
        print_row("dlopen + dlsym + dlclose", "in-process ELF", r_dl);
    }

    bench_res_t r_fread = bench_motor_fread(stream_path);
    print_row("QCOS motor (fread, 17 MB)", "in-process", r_fread);

    bench_res_t r_mmap = bench_motor_mmap(stream_path);
    print_row("QCOS motor (mmap zero-copy)", "in-process", r_mmap);

    bench_res_t r_wx = bench_resident_wx(1000000);
    print_row("QCOS resident table (W^X)", "in-process", r_wx);

    bench_res_t r_mod;
    long sample = 0;
    int has_mod = (bench_qos_module(qos_path, 1000000, &r_mod, &sample) == 0);
    if (has_mod) {
        print_row("QCOS mod_real.qos (C11 W^X)", "in-process", r_mod);
    }

    printf("\nSummary (honest speedup & Amdahl fleet impact on this CPU):\n");
    printf("  fork+exec -> QCOS mmap stream : %.0fx faster (%.2f us -> %.2f ns)\n",
           r_fork.ns_per_op / r_mmap.ns_per_op, r_fork.ns_per_op / 1000.0, r_mmap.ns_per_op);
    if (has_dl) {
        printf("  dlopen    -> QCOS W^X table   : %.0fx faster (%.2f us -> %.2f ns)\n",
               r_dl.ns_per_op / r_wx.ns_per_op, r_dl.ns_per_op / 1000.0, r_wx.ns_per_op);
    }
    if (has_mod) {
        printf("  mod_real.qos (GCC C11 -> elf2qos.py -> W^X): f(42) = 0x%016lx @ %.2f ns/call\n",
               (unsigned long)sample, r_mod.ns_per_op);
    }

    double t_tax_us = r_fork.ns_per_op / 1000.0;
    printf("\nAmdahl estimate (servers off the plug vs fork+exec on this machine):\n");
    printf("  100 us useful work : %.1f%% fleet saved\n", 100.0 * t_tax_us / (t_tax_us + 100.0));
    printf("  1.0 ms useful work : %.1f%% fleet saved\n", 100.0 * t_tax_us / (t_tax_us + 1000.0));
    printf("  100 ms useful work : %.1f%% fleet saved (not the bottleneck)\n\n",
           100.0 * t_tax_us / (t_tax_us + 100000.0));

    unlink(stream_path);
    return 0;
}
