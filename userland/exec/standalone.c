/** @file standalone.c
 * @brief Adapt a build-selected native command to standard descriptors and redirected text output.
 */
#include "cmd.h"

/** @brief Initialize standard descriptors and invoke the selected command, bypassing text conversion for CAT. */
int
main(int argc, kword_t **argv)
{
        struct u_io io;
#if DAIMOS_CMD_PROGRAM != CMD_PROGRAM_CAT
        int sink;
        int rc;
#endif

        io.in_fd = 0;
        io.out_fd = 1;
        io.err_fd = 2;
#if DAIMOS_CMD_PROGRAM == CMD_PROGRAM_CAT
        /* CAT writes word streams and complete record encodings itself. */
        return CMD_PROGRAM_ENTRY(DAIMOS_CMD_TOKEN)(argc, argv, &io);
#else
        /* Native text files and pipes carry S6REC records.  Keep terminal
         * output character-oriented, but adapt redirected CMD output through
         * the same bounded text sink used by the other standalone utilities. */
        sink = dsys_isatty(io.out_fd) < 0 &&
            u_text_sink_attach(io.out_fd) == 0;
        rc = CMD_PROGRAM_ENTRY(DAIMOS_CMD_TOKEN)(argc, argv, &io);
        if (sink && u_text_sink_detach() != 0)
                rc = 1;
        return rc;
#endif
}
