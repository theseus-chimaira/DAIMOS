#include "cat_stream-v20261212-1.h"

/* Preserve the public V1814 entry in its own archive member. CAT knows
 * the terminal mode already and must not link the adapter. */
int
u_text_copy_line(struct u_text_reader *r, int out_fd)
{
        int rc;
        rc = u_cat_plain_v1(r, out_fd, dsys_isatty(out_fd) >= 0);
        return rc == U_CAT_WRITE_ERROR ? U_TEXT_ERROR : rc;
}
