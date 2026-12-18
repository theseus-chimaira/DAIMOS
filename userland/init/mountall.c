/** @file mountall.c
 * @brief Apply the FSTAB userspace mount policy for native DTFS and MEMFS.
 */
#include <string.h>
#include "text.h"

#define MOUNTALL_LINE_MAX 127U

/** @brief Parse a nonempty unsigned decimal field with the pre-multiply bound used by FSTAB. */
static int
parse_uint(const char *s, unsigned int *vp)
{
        unsigned int v;
        unsigned int i;

        if (s == 0 || s[0] == 0)
                return -1;
        v = 0U;
        for (i = 0U; s[i] != 0; ++i) {
                if (s[i] < '0' || s[i] > '9')
                        return -1;
                if (v > 077777U)
                        return -1;
                v = v * 10U + (unsigned int)(s[i] - '0');
        }
        *vp = v;
        return 0;
}

/*
 * FSTAB V1 contains policy, not device discovery:
 *
 *     MEMFS:/existing/mount/point:words[:PERSIST]
 *     DTFS:/DEV/DTCn:/existing/mount/point:RW
 *
 * Blank lines and comments beginning with '#' are ignored.  MEMFS is a
 * singleton provider, so at most one MEMFS entry can succeed.
 */
static int
mount_line(char *line, int *temp_memfs)
{
    char *field[4];
    kword_t path[U_PATH_WORDS];
    kword_t device[U_PATH_WORDS];
        unsigned int words;
        unsigned int flags;
        int n;

    n = u_text_fields(line, field, 4U);
    if (n == 0)
        return 1;
    if (n == 4 && (strcmp(field[0], "DTFS") == 0)) {
        /* The lowmem tape profile mounts only a native writable DTFS;
         * the kernel still validates both the device and on-media format.
         * No device-specific policy is introduced into resident KCORE. */
        if ((strcmp(field[3], "RW") != 0) ||
            u_s6_pack(device, U_PATH_WORDS, field[1]) != 0 ||
            u_s6_pack(path, U_PATH_WORDS, field[2]) != 0)
            return -1;
        return dsys_dtfs_mount(device, path, SYS_DTFS_TYPE_NATIVE) == 0 ?
            0 : -1;
    }
        flags = 0U;
        if ((n != 3 && n != 4) || (strcmp(field[0], "MEMFS") != 0) ||
            parse_uint(field[2], &words) != 0 ||
            u_s6_pack(path, U_PATH_WORDS, field[1]) != 0)
                return -1;
        if (n == 4) {
                if ((strcmp(field[3], "PERSIST") != 0))
                        return -1;
                flags = 0002U;
        }
        if (dsys_memfs_mount(path, words, flags) != 0)
                return -1;
        if ((strcmp(field[1], "/TEMP") == 0))
                *temp_memfs = 1;
        return 0;
}

/** @brief Read /CONFIG/FSTAB records and apply each requested mount, stopping on invalid input or failure. */
int
main(void)
{
        struct u_text_reader r;
        char line[MOUNTALL_LINE_MAX + 1U];
        int n;
        int failed;
        int temp_memfs;

        failed = 0;
        temp_memfs = 0;
        r.fd = -1;
        if (u_text_open(&r, "/CONFIG/FSTAB") != 0)
                return 2;
        for (;;) {
                n = u_text_getline(&r, line, sizeof(line));
                if (n == U_TEXT_EOF)
                        break;
                if (n < 0 || mount_line(line, &temp_memfs) < 0) {
                        failed = 1;
                        break;
                }
        }
        u_text_close(&r);
        if (failed)
                return 1;
        /* A filesystem not requested in FSTAB is not a boot warning.
         * A requested but unsuccessful mount is already reported above. */
        return 0;
}
