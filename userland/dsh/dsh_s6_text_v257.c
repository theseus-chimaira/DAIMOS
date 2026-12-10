/* Optional text comparison; retained for callers in other profiles. */
#include "dsh.h"

int
dsh_s6_eq_text(const struct dsh_s6 *s, const char *text)
{
        unsigned int i;
        int ch;
        int want;

        if (s == 0 || text == 0)
                return 0;
        for (i = 0U; i < s->len; ++i) {
                ch = (unsigned char)*text++;
                if (ch == 0)
                        return 0;
                want = ch;
                if (want >= 'a' && want <= 'z')
                        want -= 'a' - 'A';
                if (dsh_s6_get(s, i) != want)
                        return 0;
        }
        return *text == 0;
}
