/* Common streaming MAN and HELP topic selection. No shell state. */
#include <string.h>
#include "sixmd.h"
#include "text.h"
#include "pdp10-sixbit.h"

#define SIXMD_LINE_CHARS 256U

/* The heading delimiter is restored before rendering the source record. */
static int
match_topic(char *line, const kword_t *topic)
{
        char *end;
        char saved;
        int found;

        if (line[0] != '#' || line[1] != ' ' ||
            line[2] != '@' || line[3] != '?')
                return 0;
        line += 4;
        end = line;
        while (*end && *end != ' ' && *end != '-')
                ++end;
        saved = *end;
        *end = 0;
        found = u_s6_eq(topic, line);
        *end = saved;
        return found;
}

/** @brief Stream a selected manual topic; short-help mode emits usage and option/operand sections. */
int
sixmd_render_topic(const char *path, const kword_t *topic,
    int fd, int short_help)
{
        static const kword_t bracket[] = {
                7UL, PDP10_SIX6('B','R','A','C','K','E'),
                PDP10_SIX6('T',' ',' ',' ',' ',' ')
        };
        struct u_text_reader r;
        char line[SIXMD_LINE_CHARS];
        int selected, rc;

        if (!topic || (topic[0] & 0777777UL) >= U_ARG_WORDS * 6U)
                return 1;
        if (u_s6_eq(topic, "["))
                topic = bracket;
        if (u_text_open(&r, path) != 0)
                return -1;
        /* Full mode keeps every record. Short mode tracks section headings. */
        selected = short_help ? 0 : -1;
        while ((rc = u_text_getline(&r, line, sizeof(line))) >= 0) {
                if (!topic && line[0] == '%' && line[1] == 'S')
                        break;
                if (topic) {
                        if (!match_topic(line, topic))
                                continue;
                        topic = 0;
                } else if (selected >= 0) {
                        if (line[0] == '#' && line[1] == '#' && line[2] == ' ') {
                                const char *section = line + 3;
                                /* Ordinary interface headings document a
                                 * grammar outside the semantic V1 subset. */
                                if (section[0] == '@' && section[1] == '?')
                                        section += 2;
                                selected = (strcmp(section, "OPTIONS") == 0) ||
                                    (strcmp(section, "OPTIONS ONCE") == 0) ||
                                    (strcmp(section, "OPTIONS ANYWHERE") == 0) ||
                                    (strcmp(section, "OPERANDS") == 0);
                        }
                        if (!selected) {
                                const char *usage = "USAGE IS ";
                                const char *s = line;
                                while (*usage && *s == *usage) {
                                        ++s;
                                        ++usage;
                                }
                                if (*usage)
                                        continue;
                        }
                }
                if (sixmd_render_line(fd, line) != 0) {
                        u_text_close(&r);
                        return 1;
                }
        }
        u_text_close(&r);
        if (rc == U_TEXT_ERROR)
                return 2;
        return topic ? 1 : 0;
}
