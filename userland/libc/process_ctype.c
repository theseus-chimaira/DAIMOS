/** @file process_ctype.c
 * @brief Provide process termination and basic native character classification for the C runtime.
 */
#include "dsys.h"

/** @brief Terminate the current process with SYS_EXIT and never return to its caller. */
void
exit(int status)
{
        (void)dsys_exit(status);
        for (;;)
                ;
}

/* A genuine abnormal process termination, not a test-only trap. */
void
abort(void)
{
        exit(134);
}

/** @brief Test whether the supplied character is an ASCII decimal digit. */
int
isdigit(int ch)
{
        return ch >= '0' && ch <= '9';
}

/** @brief Test whether the supplied character is a C whitespace character. */
int
isspace(int ch)
{
        return ch == ' ' || ch == '\t' || ch == '\n' ||
            ch == '\r' || ch == '\f' || ch == '\v';
}
