#include "jrq_motor_tbl.h"
#include <stdio.h>
#include <stdint.h>

/* rotina 0: retorna 42  (mov eax,42; ret) */
static const unsigned char r1[] = {0xB8, 42, 0, 0, 0, 0xC3};
/* rotina 1: retorna argumento+1 (lea eax,[rdi+1]; ret) */
static const unsigned char r2[] = {0x8D, 0x47, 0x01, 0xC3};

int main(int argc, char **argv) {
    const char *out_path = (argc > 1) ? argv[1] : "sistema.qos";
    FILE *f = fopen(out_path, "wb");
    if (!f) {
        perror("fopen");
        return 1;
    }

    uint16_t ctrl = JQ_TIER_L2 | JQ_FLAG_RESIDENT;
    uint64_t desc;

    desc = jq_pack_desc(ctrl, sizeof(r1));
    if (fwrite(&desc, 8, 1, f) != 1 || fwrite(r1, 1, sizeof(r1), f) != sizeof(r1)) {
        perror("fwrite");
        fclose(f);
        return 1;
    }

    desc = jq_pack_desc(ctrl, sizeof(r2));
    if (fwrite(&desc, 8, 1, f) != 1 || fwrite(r2, 1, sizeof(r2), f) != sizeof(r2)) {
        perror("fwrite");
        fclose(f);
        return 1;
    }

    desc = 0; /* descritor zero encerra o stream */
    if (fwrite(&desc, 8, 1, f) != 1) {
        perror("fwrite");
        fclose(f);
        return 1;
    }

    fclose(f);
    printf("%s gerado: 2 rotinas (packed64 ctrl=0x%04x) + terminador zero\n", out_path, ctrl);
    return 0;
}
