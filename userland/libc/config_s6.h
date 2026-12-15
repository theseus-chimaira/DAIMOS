#ifndef U_CONFIG_S6_H
#define U_CONFIG_S6_H
#include "text.h"
struct u_s6_field {
        unsigned int first;
        unsigned int len;
};
int u_config_fields_s6(const kword_t *line, unsigned int len,
    unsigned int delimiter, struct u_s6_field *field, unsigned int max);
int u_config_open_s6(const kword_t *path);
/* One nonempty trimmed field of at most six characters; zero otherwise. */
kword_t u_config_word_s6(const kword_t *line,
    const struct u_s6_field *field);
#endif
