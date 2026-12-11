/* Portable fixed-object copy; native GCC uses the same assembly leaf. */
#include "dsh.h"

int
dsh_s6_copy(struct dsh_s6 *dst, const struct dsh_s6 *src)
{
        if (dst == 0 || src == 0)
                return -1;
        *dst = *src;
        return 0;
}
