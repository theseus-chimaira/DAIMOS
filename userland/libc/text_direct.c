/** @file text_direct.c
 * @brief Read one packed TEXT record without buffering ahead; drain oversized records and clear unused storage.
 */
#include "text.h"

#define U_S6REC_TYPE_SHIFT 30U
#define U_S6REC_TYPE_MASK  077UL
#define U_S6REC_TEXT       1U
#define U_S6REC_LEN_MASK   077777777UL

/* Direct-only packed decoder, specialized from text.c. */
int
u_text_getpacked_fd(int fd, kword_t *buf,
    unsigned int words)
{
        kword_t header, word;
        int len, payload, left, rc;
        kword_t *dst;

        if (fd < 0 || !buf || !words)
                return U_TEXT_ERROR;
        rc = dsys_read_words(fd, &header, 1U);
        if (rc == 0)
                return U_TEXT_EOF;
        if (rc != 1 || (header >> U_S6REC_TYPE_SHIFT) != U_S6REC_TEXT)
                return U_TEXT_ERROR;
        len = (int)(header & U_S6REC_LEN_MASK);
        payload = (len + 5) / 6;
        left = payload;
        if ((unsigned int)payload > words) {
                /* Oversized records are consumed, without touching buf. */
                while (left-- > 0) {
                        rc = dsys_read_words(fd, &word, 1U);
                        if (rc != 1)
                                return U_TEXT_ERROR;
                }
                return U_TEXT_ERROR;
        }
        dst = buf;
        while (left > 0) {
                rc = dsys_read_words(fd, dst, (unsigned int)left);
                if (rc <= 0 || rc > left)
                        return U_TEXT_ERROR;
                dst += rc;
                left -= rc;
        }
        while ((unsigned int)payload++ < words)
                *dst++ = 0;
        return len;
}
