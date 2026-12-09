/* Common streaming MAN and HELP topic selection. No shell state. */
#include "sixmd-v1.h"
#include "text.h"

#define SIXMD_LINE_CHARS 256U

static int
same_text(const char *a, const char *b)
{
        while (*a == *b) {
                if (!*a)
                        return 1;
                ++a;
                ++b;
        }
        return 0;
}

/* The heading delimiter is restored before rendering the source record. */
static int
match_topic(char *line, const kword_t *topic, int bracket)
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
        found = bracket ? same_text(line, "BRACKET") : u_s6_eq(topic, line);
        *end = saved;
        return found;
}

int
sixmd_render_topic_v1(const char *path, const kword_t *topic,
    int fd, int short_help)
{
        struct u_text_reader r;
        char line[SIXMD_LINE_CHARS];
        int found, selected, bracket, rc;

        if (!topic || (topic[0] & 0777777UL) >= U_ARG_WORDS * 6U)
                return 1;
        bracket = u_s6_eq(topic, "[");
        if (u_text_open(&r, path) != 0)
                return -1;
        found = 0;
        selected = 0;
        while ((rc = u_text_getline(&r, line, sizeof(line))) >= 0) {
                if (found && line[0] == '%' && line[1] == 'S')
                        break;
                if (!found) {
                        if (!match_topic(line, topic, bracket))
                                continue;
                        found = 1;
                } else if (short_help) {
                        if (line[0] == '#' && line[1] == '#' && line[2] == ' ') {
                                const char *section = line + 3;
                                /* Ordinary interface headings document a
                                 * grammar outside the semantic V1 subset. */
                                if (section[0] == '@' && section[1] == '?')
                                        section += 2;
                                selected = same_text(section, "OPTIONS") ||
                                    same_text(section, "OPTIONS ONCE") ||
                                    same_text(section, "OPTIONS ANYWHERE") ||
                                    same_text(section, "OPERANDS");
                        }
                        if (!selected && !(line[0] == 'U' && line[1] == 'S' &&
                            line[2] == 'A' && line[3] == 'G' && line[4] == 'E' &&
                            line[5] == ' ' && line[6] == 'I' && line[7] == 'S' &&
                            line[8] == ' '))
                                continue;
                }
                if (sixmd_render_line_v1(fd, line) != 0) {
                        u_text_close(&r);
                        return 1;
                }
        }
        u_text_close(&r);
        if (rc == U_TEXT_ERROR)
                return 2;
        return found ? 0 : 1;
}
