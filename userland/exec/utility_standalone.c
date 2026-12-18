/** @file utility_standalone.c
 * @brief Adapt a build-selected utility to standard I/O descriptors and native redirected text output.
 */
#include "utility.h"

#ifndef DAIMOS_UTILITY_PROGRAM
#define DAIMOS_UTILITY_PROGRAM 0
#endif

/** @brief Invoke the selected utility with inherited environment and appropriate output sink lifetime. */
int
main(int argc, kword_t **argv, kword_t **envp)
{
        struct u_io io;
#if DAIMOS_UTILITY_PROGRAM != UTILITY_PROGRAM_TRUE && \
    DAIMOS_UTILITY_PROGRAM != UTILITY_PROGRAM_FALSE && \
    DAIMOS_UTILITY_PROGRAM != UTILITY_PROGRAM_CMP
        int sink;
#endif
        int rc;

        io.in_fd = 0;
        io.out_fd = 1;
        io.err_fd = 2;
#if DAIMOS_UTILITY_PROGRAM != UTILITY_PROGRAM_TRUE && \
    DAIMOS_UTILITY_PROGRAM != UTILITY_PROGRAM_FALSE && \
    DAIMOS_UTILITY_PROGRAM != UTILITY_PROGRAM_CMP
        sink = dsys_isatty(io.out_fd) < 0 && u_text_sink_attach(io.out_fd) == 0;
#endif
        rc = UTILITY_PROGRAM_ENTRY(DAIMOS_UTILITY_TOKEN)(argc, argv, envp,
            &io);
#if DAIMOS_UTILITY_PROGRAM != UTILITY_PROGRAM_TRUE && \
    DAIMOS_UTILITY_PROGRAM != UTILITY_PROGRAM_FALSE && \
    DAIMOS_UTILITY_PROGRAM != UTILITY_PROGRAM_CMP
        if (sink && u_text_sink_detach() != 0)
                rc = 1;
#endif
        return rc;
}
