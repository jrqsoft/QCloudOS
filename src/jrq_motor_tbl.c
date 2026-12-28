#define _POSIX_C_SOURCE 200809L
#include "jrq_motor_tbl.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

uint64_t jq_fnv1a64(const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < len; i++) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

int jq_validate_tbl_buffer(const void *buf, size_t len, int is_root_domain) {
    if (!buf || len < sizeof(jq_tbl_hdr_t)) {
        return -EINVAL;
    }

    jq_tbl_hdr_t hdr;
    memcpy(&hdr, buf, sizeof(hdr));

    if (hdr.magic != JQ_TBL_MAGIC || hdr.version != JQ_TBL_VERSION) {
        return -EBADMSG;
    }

    if (hdr.table_len != (uint64_t)len) {
        return -EBADMSG;
    }

    if ((uint64_t)hdr.entry_cnt > (JQ_TBL_MAX_BYTES - sizeof(jq_tbl_hdr_t)) / sizeof(jq_tbl_entry_t)) {
        return -EBADMSG;
    }

    size_t expected_entries_len = (size_t)hdr.entry_cnt * sizeof(jq_tbl_entry_t);
    if (sizeof(jq_tbl_hdr_t) + expected_entries_len != len) {
        return -EBADMSG;
    }

    const uint8_t *payload = (const uint8_t *)buf + sizeof(jq_tbl_hdr_t);
    if (jq_fnv1a64(payload, expected_entries_len) != hdr.checksum64) {
        return -EILSEQ;
    }

    if (!is_root_domain) {
        for (uint32_t i = 0; i < hdr.entry_cnt; i++) {
            jq_tbl_entry_t entry;
            memcpy(&entry, payload + (size_t)i * sizeof(entry), sizeof(entry));
            uint16_t ctrl = jq_get_ctrl(entry.packed);
            uint8_t tier = ctrl & 0x3u;
            if (!(ctrl & JQ_FLAG_USER_CTX)) {
                return -EPERM;
            }
            if ((ctrl & JQ_FLAG_RESIDENT) && tier >= JQ_TIER_L2) {
                return -EPERM;
            }
        }
    }

    return 0;
}

int jq_load_motor_tbl(const char *path, int require_root_owner,
                      void **out_buf, size_t *out_len) {
    if (!path || !out_buf || !out_len) {
        return -EINVAL;
    }

    int fd = open(path, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) {
        return -errno;
    }

    struct stat st;
    if (fstat(fd, &st) < 0 || !S_ISREG(st.st_mode)) {
        close(fd);
        return -EINVAL;
    }

    if (require_root_owner) {
        if (st.st_uid != 0 || (st.st_mode & (S_IWGRP | S_IWOTH)) != 0) {
            close(fd);
            return -EACCES;
        }
    }

    if (st.st_size < (off_t)sizeof(jq_tbl_hdr_t) ||
        (uint64_t)st.st_size > JQ_TBL_MAX_BYTES) {
        close(fd);
        return -EFBIG;
    }

    size_t len = (size_t)st.st_size;
    void *buf = malloc(len);
    if (!buf) {
        close(fd);
        return -ENOMEM;
    }

    size_t got = 0;
    while (got < len) {
        ssize_t n = read(fd, (uint8_t *)buf + got, len - got);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            free(buf);
            close(fd);
            return -errno;
        }
        if (n == 0) {
            free(buf);
            close(fd);
            return -EIO;
        }
        got += (size_t)n;
    }
    close(fd);

    int rc = jq_validate_tbl_buffer(buf, len, require_root_owner);
    if (rc != 0) {
        free(buf);
        return rc;
    }

    *out_buf = buf;
    *out_len = len;
    return 0;
}
