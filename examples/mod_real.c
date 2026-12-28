/* Real C11 freestanding module compiled by GCC -> stripped by tools/elf2qos.py ->
 * loaded with W^X mprotect(RX) and executed directly by Q-Cloud OS.
 *
 * Uses a .rodata lookup table (RIP-relative addressing) + real integer mixing
 * to prove non-trivial compiled C runs directly from a headerless .qos stream.
 */
#include <stdint.h>

static const uint64_t k_mix_lut[8] = {
    0x9e3779b97f4a7c15ULL,
    0xbf58476d1ce4e5b9ULL,
    0x94d049bb133111ebULL,
    0x2545f4914f6cdd1dULL,
    0x517cc1b727220a95ULL,
    0xd6e8feb86659fd93ULL,
    0xa24baed4963ee407ULL,
    0x9fb21c651e98df25ULL
};

static uint64_t splitmix_step(uint64_t x) {
    uint64_t z = x + k_mix_lut[x & 7u];
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

__attribute__((section(".text.entry"), used))
long qcos_entry(long arg) {
    uint64_t u = (uint64_t)arg;
    uint64_t h = splitmix_step(u);
    return (long)(h & 0x7fffffffffffffffULL);
}
