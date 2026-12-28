#define _POSIX_C_SOURCE 200809L
#include "jrq_motor_tbl.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void build_table(unsigned char *buf, jq_tbl_entry_t *entries,
                        uint32_t cnt, uint16_t hdr_flags) {
    size_t entries_len = (size_t)cnt * sizeof(jq_tbl_entry_t);
    size_t total_len = sizeof(jq_tbl_hdr_t) + entries_len;
    jq_tbl_hdr_t h = {
        .magic      = JQ_TBL_MAGIC,
        .version    = JQ_TBL_VERSION,
        .hdr_flags  = hdr_flags,
        .entry_cnt  = cnt,
        .table_len  = total_len,
        .checksum64 = jq_fnv1a64(entries, entries_len)
    };
    memcpy(buf, &h, sizeof(h));
    memcpy(buf + sizeof(h), entries, entries_len);
}

int main(void) {
    printf("hdr=%zu entry=%zu\n", sizeof(jq_tbl_hdr_t), sizeof(jq_tbl_entry_t));
    assert(sizeof(jq_tbl_hdr_t) == 32 && sizeof(jq_tbl_entry_t) == 32);

    /* 1. Root table with L2 resident entry */
    unsigned char buf[32 + 64];
    jq_tbl_entry_t e[2];
    memset(e, 0, sizeof(e));
    e[0].packed = jq_pack_desc(JQ_TIER_L2 | JQ_FLAG_RESIDENT, 10786);
    e[0].opcode = 1;
    e[1].packed = jq_pack_desc(JQ_TIER_RAM | JQ_FLAG_USER_CTX, 42);
    e[1].opcode = 2;
    build_table(buf, e, 2, 0);

    int rc = jq_validate_tbl_buffer(buf, sizeof(buf), 1);
    printf("[PASS] root valida: %d\n", rc);
    assert(rc == 0);

    /* 2. User domain must reject non-user / L2 resident escalation */
    rc = jq_validate_tbl_buffer(buf, sizeof(buf), 0);
    printf("[PASS] user com L2 residente bloqueado: %d (esperado %d EPERM)\n", rc, -EPERM);
    assert(rc == -EPERM);

    /* 3. Packed 48-bit size round-trip */
    uint64_t sz = jq_get_size(e[0].packed);
    printf("[PASS] size volta: %llu (ctrl=0x%04x)\n",
           (unsigned long long)sz, jq_get_ctrl(e[0].packed));
    assert(sz == 10786);

    /* 4. Valid user-domain table (USER_CTX + RAM/L3 only) */
    jq_tbl_entry_t ue[2];
    memset(ue, 0, sizeof(ue));
    ue[0].packed = jq_pack_desc(JQ_TIER_RAM | JQ_FLAG_USER_CTX, 1024);
    ue[0].opcode = 1;
    ue[1].packed = jq_pack_desc(JQ_TIER_L3 | JQ_FLAG_USER_CTX | JQ_FLAG_RESIDENT, 2048);
    ue[1].opcode = 2;
    unsigned char ubuf[32 + 64];
    build_table(ubuf, ue, 2, JQ_HDR_USER_DOMAIN);
    rc = jq_validate_tbl_buffer(ubuf, sizeof(ubuf), 0);
    printf("[PASS] user valida (RAM/L3): %d\n", rc);
    assert(rc == 0);

    /* 5. User domain with USER_CTX + L2 RESIDENT must still be rejected */
    ue[1].packed = jq_pack_desc(JQ_TIER_L2 | JQ_FLAG_USER_CTX | JQ_FLAG_RESIDENT, 2048);
    build_table(ubuf, ue, 2, JQ_HDR_USER_DOMAIN);
    rc = jq_validate_tbl_buffer(ubuf, sizeof(ubuf), 0);
    printf("[PASS] user tentando forcar L2 residente bloqueado: %d\n", rc);
    assert(rc == -EPERM);

    /* 6. Single-bit corruption detection via FNV-1a 64-bit */
    buf[40] ^= 1;
    rc = jq_validate_tbl_buffer(buf, sizeof(buf), 1);
    printf("[PASS] corrompida: %d (esperado %d EILSEQ)\n", rc, -EILSEQ);
    assert(rc == -EILSEQ);

    /* 7. Overflow / malformed header checks */
    jq_tbl_hdr_t bad_hdr;
    memcpy(&bad_hdr, buf, sizeof(bad_hdr));
    bad_hdr.entry_cnt = 0xFFFFFFFFu;
    memcpy(buf, &bad_hdr, sizeof(bad_hdr));
    rc = jq_validate_tbl_buffer(buf, sizeof(buf), 1);
    printf("[PASS] entry_cnt overflow bloqueado: %d\n", rc);
    assert(rc == -EBADMSG);

    rc = jq_validate_tbl_buffer(buf, 16, 1);
    printf("[PASS] buffer truncado bloqueado: %d\n", rc);
    assert(rc == -EINVAL);

    /* 8. File load + O_NOFOLLOW symlink protection */
    const char *tmp_tbl = "/tmp/qcos_test_motor.tbl";
    const char *tmp_lnk = "/tmp/qcos_test_motor.lnk";
    unlink(tmp_tbl);
    unlink(tmp_lnk);

    ue[1].packed = jq_pack_desc(JQ_TIER_L3 | JQ_FLAG_USER_CTX | JQ_FLAG_RESIDENT, 2048);
    build_table(ubuf, ue, 2, JQ_HDR_USER_DOMAIN);
    FILE *fp = fopen(tmp_tbl, "wb");
    assert(fp != NULL);
    assert(fwrite(ubuf, 1, sizeof(ubuf), fp) == sizeof(ubuf));
    fclose(fp);

    void *loaded = NULL;
    size_t loaded_len = 0;
    rc = jq_load_motor_tbl(tmp_tbl, 0, &loaded, &loaded_len);
    printf("[PASS] jq_load_motor_tbl arquivo valido: %d (%zu bytes)\n", rc, loaded_len);
    assert(rc == 0 && loaded != NULL && loaded_len == sizeof(ubuf));
    free(loaded);

    assert(symlink(tmp_tbl, tmp_lnk) == 0);
    rc = jq_load_motor_tbl(tmp_lnk, 0, &loaded, &loaded_len);
    printf("[PASS] O_NOFOLLOW bloqueou symlink: %d (esperado %d ELOOP)\n", rc, -ELOOP);
    assert(rc == -ELOOP);

    unlink(tmp_lnk);
    unlink(tmp_tbl);
    printf("Todos os 8 testes de tabela/politica passaram.\n");
    return 0;
}
