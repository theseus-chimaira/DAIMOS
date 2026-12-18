/** @file logevent.c
 * @brief Construct fixed two-word event payloads for the kernel log control interface.
 */
#include "logevent.h"
#include "logstore.h"

#ifndef ULOG_STACK_RECORD
static kword_t ulog_record[BLOCKSET_BLOCK_WORDS];
#endif

/** @brief Validate severity and source, stamp the event, and append its code and value through SYS_LOGCTL. */
int
ulog_event(unsigned int severity, unsigned int source,
    kword_t code, kword_t value)
{
#ifdef ULOG_STACK_RECORD
        kword_t ulog_record[BLOCKSET_BLOCK_WORDS];
#endif
        unsigned int i;

        if (severity > 077U || source > 07777U)
                return -1;
        for (i = 0U; i < BLOCKSET_BLOCK_WORDS; ++i)
                ulog_record[i] = 0UL;
        ulog_record[2] = dsys_gettime() & LOGSTORE_WORD_MASK;
        ulog_record[3] = ((kword_t)severity << 30) |
            ((kword_t)source << 18) | 2UL;
        ulog_record[4] = code & LOGSTORE_WORD_MASK;
        ulog_record[5] = value & LOGSTORE_WORD_MASK;
        return dsys_logctl(SYS_LOGCTL_APPEND, 0UL, ulog_record);
}
