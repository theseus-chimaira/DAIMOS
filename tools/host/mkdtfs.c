/* mkdtfs.c -- initialize a new, empty native writable DTFS DECtape image.
 *
 * Keep existing media immutable during image rebuilds.  The native directory
 * uses the exact format written by the PDP-6 MKFS.DTFS command.
 */
#define _POSIX_C_SOURCE 200809L
#include "tsfs-format.h"
#include "../../userland/libc/volume_id.h"
#include "../../system/kernel/fs/dtfs_identity.h"
#include "../../system/kernel/fs/dtfs_intent.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

#define DTFS_DIRECTORY_BLOCK 0144U
#define DTFS_DIRECTORY_MAGIC_WORD 0177U
#define DTFS_NATIVE_MAGIC UINT64_C(0446446630000)
#define DTFS_OWNER_RESERVED 036U
#define DTFS_OWNER_NATIVE_TAG 035U

/* Policy supplies a unique site and permits at most one issue per slot. */
static int
new_volume_id(const char *arg, uint64_t words[DTFS_INTENT_USED_WORDS])
{
    unsigned int site = 0;
    unsigned long slot, id;
    time_t now;
    struct tm utc;

    if (!*arg)
        return -1;
    for (; *arg; ++arg) {
        if (*arg < '0' || *arg > '9')
            return -1;
        site = site * 10U + (unsigned int)(*arg - '0');
        if (site > 63U)
            return -1;
    }
    now = time((time_t *)0);
    if (now == (time_t)-1 || !gmtime_r(&now, &utc) ||
        volume_id_time((unsigned int)(utc.tm_year + 1900),
            (unsigned int)(utc.tm_mon + 1), (unsigned int)utc.tm_mday,
            (unsigned int)utc.tm_hour, (unsigned int)utc.tm_min,
            (unsigned int)utc.tm_sec, &slot) != 0 ||
        volume_id_generate(slot, site, &id) != 0)
        return -1;
    words[DTFS_ID_MAGIC_WORD] = DTFS_INTENT_MAGIC;
    words[DTFS_ID_WORD] = id;
    words[DTFS_ID_CHECK_WORD] = DTFS_ID_CHECK(id);
    words[DTFS_INTENT_STATE_WORD] = 0;
    words[DTFS_INTENT_SEAL_WORD] = DTFS_INTENT_SEAL(id, 0UL);
    return 0;
}

/** @brief Write one 18-bit halfword in a four-byte little-endian container, retrying interruptions and short writes. */
static int
write_half(int fd, uint32_t half)
{
    unsigned char b[4];
    size_t written;

    b[0] = (unsigned char)half;
    b[1] = (unsigned char)(half >> 8);
    b[2] = (unsigned char)(half >> 16);
    b[3] = (unsigned char)(half >> 24);
    written = 0;
    while (written < sizeof(b)) {
        ssize_t n = write(fd, b + written, sizeof(b) - written);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
        written += (size_t)n;
    }
    return 0;
}

/** @brief Exclusively create a native DTFS image with generated volume identity and reserved directory metadata. */
int
main(int argc, char **argv)
{
    int fd;
    unsigned int i;
    uint64_t word;
    const char *path;
    uint64_t volume_id[DTFS_INTENT_USED_WORDS];
    if (argc != 5 || strcmp(argv[1], "-s") != 0 ||
        strcmp(argv[3], "-o") != 0) {
        fprintf(stderr, "usage: mkdtfs -s site -o new-native-dtfs-image\n");
        return 2;
    }
    path = argv[4];
    if (new_volume_id(argv[2], volume_id) != 0) {
        fprintf(stderr, "mkdtfs: invalid site or UTC time\n");
        return 1;
    }
    fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) {
        perror(path);
        return 1;
    }
    for (i = 0; i < TSFS_BLOCK_COUNT * TSFS_BLOCK_WORDS; ++i) {
        unsigned int position = i - DTFS_DIRECTORY_BLOCK * TSFS_BLOCK_WORDS;

        word = 0;
        if (i < DTFS_INTENT_USED_WORDS)
            word = volume_id[i];
        else if (i == DTFS_DIRECTORY_BLOCK * TSFS_BLOCK_WORDS)
            word = (uint64_t)DTFS_OWNER_RESERVED << 31;
        else if (position == 14U)
            word = (uint64_t)DTFS_OWNER_RESERVED << 21;
        else if (position == 82U)
            word = ((uint64_t)DTFS_OWNER_NATIVE_TAG << 11) |
                ((uint64_t)DTFS_OWNER_NATIVE_TAG << 6) |
                ((uint64_t)DTFS_OWNER_NATIVE_TAG << 1);
        else if (position == DTFS_DIRECTORY_MAGIC_WORD)
            word = DTFS_NATIVE_MAGIC;
        if (write_half(fd, (uint32_t)((word >> 18) & TSFS_HALF_MASK)) != 0 ||
            write_half(fd, (uint32_t)(word & TSFS_HALF_MASK)) != 0) {
            perror(path);
            close(fd);
            unlink(path); /* Only the newly created, incomplete file. */
            return 1;
        }
    }
    if (close(fd) != 0) {
        perror(path);
        unlink(path);
        return 1;
    }
    return 0;
}
