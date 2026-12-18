/*

Copyright (c) 1993, 1994, 1998  The Open Group

Permission to use, copy, modify, distribute, and sell this software and its
documentation for any purpose is hereby granted without fee, provided that
the above copyright notice appear in all copies and that both that
copyright notice and this permission notice appear in supporting
documentation.

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL THE
OPEN GROUP BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN
AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

Except as contained in this notice, the name of The Open Group shall not be
used in advertising or otherwise to promote the sale, use or other dealings
in this Software without prior written authorization from The Open Group.

*/

#include "def.h"

#include "ifparser.h"

struct _parse_data {
    struct filepointer *filep;
    struct inclist *inc;
    const char *filename;
    const char *line;
};

/* Resolve feature-test header names using the same ordered include list. */
static int
my_eval_include(IfParser *ip, const char *name, int len, int next,
                int quoted)
{
    struct _parse_data *pd = ip->data;
    const char **dir;
    char path[PATHMAX + 1];
    struct stat st;

    if (len <= 0 || len >= PATHMAX)
        return 0;
    if (!next && (quoted || name[0] == '/')) {
        int n = snprintf(path, sizeof(path), "%.*s", len, name);
        if (n >= 0 && n < (int)sizeof(path) &&
            stat(path, &st) == 0 && !S_ISDIR(st.st_mode))
            return 1;
    }
    if (!next && quoted && pd->filename != NULL) {
        const char *slash = strrchr(pd->filename, '/');
        if (slash != NULL) {
            int n = snprintf(path, sizeof(path), "%.*s/%.*s",
                     (int)(slash - pd->filename), pd->filename,
                     len, name);
            if (n >= 0 && n < (int)sizeof(path) &&
                stat(path, &st) == 0 && !S_ISDIR(st.st_mode))
                return 1;
        }
    }
    for (dir = next ? includedirsnext : includedirs; *dir; ++dir) {
        int n = snprintf(path, sizeof(path), "%s/%.*s", *dir, len, name);
        if (n >= 0 && n < (int)sizeof(path) &&
            stat(path, &st) == 0 && !S_ISDIR(st.st_mode))
            return 1;
    }
    return 0;
}

/** @brief Print a conditional-expression diagnostic with the source filename, line and expected token. */
static const char *
my_if_errors(IfParser *ip, const char *cp, const char *expecting)
{
    struct _parse_data *pd = ip->data;
    long lineno = pd->filep->f_line;
    const char *filename = pd->filename;
    char prefix[300];
    long prefixlen;
    long i;

    snprintf(prefix, sizeof(prefix), "\"%s\":%ld", filename, lineno);
    prefixlen = (long) strlen(prefix);
    fprintf(stderr, "%s:  %s", prefix, pd->line);
    i = cp - pd->line;
    if (i > 0 && pd->line[i - 1] != '\n') {
        putc('\n', stderr);
    }
    for (i += prefixlen + 3; i > 0; i--) {
        putc(' ', stderr);
    }
    fprintf(stderr, "^--- expecting %s\n", expecting);
    return NULL;
}


#define MAXNAMELEN 256

/** @brief Copy a bounded variable name and resolve it through the include definition graph. */
static struct symtab **
lookup_variable(IfParser *ip, const char *var, int len)
{
    char tmpbuf[MAXNAMELEN + 1];
    struct _parse_data *pd = ip->data;

    if (len > MAXNAMELEN)
        return NULL;

    strncpy(tmpbuf, var, len);
    tmpbuf[len] = '\0';
    return isdefined(tmpbuf, pd->inc, NULL);
}


/** @brief Return whether the requested preprocessor symbol is defined. */
static int
my_eval_defined(IfParser *ip, const char *var, int len)
{
    if (lookup_variable(ip, var, len))
        return 1;
    else
        return 0;
}

#define isvarfirstletter(ccc) (isalpha(ccc) || (ccc) == '_')

/** @brief Resolve a symbol's stored value, following symbolic references before numeric evaluation. */
static long
my_eval_variable(IfParser *ip, const char *var, int len)
{
    long val;
    struct symtab **s;

    s = lookup_variable(ip, var, len);
    if (!s)
        return 0;
    do {
        var = (*s)->s_value;
        if (!isvarfirstletter(*var) || !strcmp((*s)->s_name, var))
            break;
        s = lookup_variable(ip, var, strlen(var));
    } while (s);

    var = ParseIfExpression(ip, var, &val);
    if (var && *var)
        debug(4, ("extraneous: '%s'\n", var));
    return val;
}

/** @brief Bind the conditional parser's diagnostic and symbol callbacks to the current source context. */
int
cppsetup(const char *filename, const char *line,
         struct filepointer *filep, struct inclist *inc)
{
    struct _parse_data pd = {
        .filep = filep,
        .inc = inc,
        .line = line,
        .filename = filename
    };
    IfParser ip = {
        .funcs.handle_error = my_if_errors,
        .funcs.eval_defined = my_eval_defined,
        .funcs.eval_include = my_eval_include,
        .funcs.eval_variable = my_eval_variable,
        .data = &pd
    };
    long val = 0;

    (void) ParseIfExpression(&ip, line, &val);
    if (val)
        return IF;
    else
        return IFFALSE;
}
