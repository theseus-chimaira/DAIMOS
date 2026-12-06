/* Shared line editing and transcript redisplay. The terminal need only
 * accept printable characters and backspace; no full screen shadow.
 */
static int
get_char(const kword_t *words, unsigned int pos)
{
        int p = (int)pos;
        return (int)((words[p / SLOTS] >>
            (36 - BITS * (p % SLOTS + 1))) & ((1UL << BITS) - 1UL)) + BASE;
}

static void
move_cursor(struct edcore_line *line, const kword_t *words, unsigned int to)
{
        while (line->cursor > to) {
                (void)u_putc(line->fd, '\b');
                --line->cursor;
        }
        while (line->cursor < to) {
                (void)u_putc(line->fd, get_char(words, line->cursor));
                ++line->cursor;
        }
}

/* VI small-word classes: whitespace, identifiers and punctuation. */
static int
word_class(int ch)
{
        if (ch == ' ' || ch == '\t')
                return 0;
        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9') || ch == '_')
                return 1;
        return 2;
}

int
KEY(struct edcore_line *line, kword_t *words, unsigned int *len,
    unsigned int capacity, int key)
{
        unsigned int pos, end, old, target;
        int code, kind;

        pos = line->cursor;
        old = *len;
        end = old;
        if (line->command && end != 0U)
                --end;
        target = pos;
        if (key == 033) {
                if (!line->command) {
                        line->command = 1;
                        if (pos != 0U)
                                --target;
                }
                move_cursor(line, words, target);
                return 0;
        }
        if (key == 002 || (line->command && key == 'h')) {
                if (pos != 0U)
                        --target;
        } else if (key == 006 || (line->command && key == 'l')) {
                if (pos < end)
                        ++target;
        } else if (line->command) {
                switch (key) {
                case '0':
                        target = 0U;
                        break;
                case 'I':
                        target = 0U;
                        while (target < old &&
                            word_class(get_char(words, target)) == 0)
                                ++target;
                        break;
                case '$':
                        target = end;
                        break;
                case 'A':
                        target = old;
                        break;
                case 'a':
                        if (old != 0U)
                                ++target;
                        break;
                case 'i':
                        break;
                case 'w':
                        if (target < old) {
                                kind = word_class(get_char(words, target));
                                while (target < old &&
                                    word_class(get_char(words, target)) == kind)
                                        ++target;
                                while (target < old &&
                                    word_class(get_char(words, target)) == 0)
                                        ++target;
                                if (target > end)
                                        target = end;
                        }
                        break;
                case 'b':
                        if (target != 0U) {
                                --target;
                                while (target != 0U &&
                                    word_class(get_char(words, target)) == 0)
                                        --target;
                                kind = word_class(get_char(words, target));
                                while (target != 0U &&
                                    word_class(get_char(words, target - 1U)) == kind)
                                        --target;
                        }
                        break;
                case 'X':
                        if (pos == 0U)
                                return -1;
                        --pos;
                        code = EDCORE_ERASE;
                        goto edit;
                case 'x':
                        if (pos >= old)
                                return -1;
                        code = EDCORE_ERASE;
                        goto edit;
                default:
                        return -1;
                }
                if (key == 'i' || key == 'I' || key == 'a' || key == 'A')
                        line->command = 0;
        } else {
                if (key == 010 || key == 0177) {
                        if (pos == 0U)
                                return 0;
                        --pos;
                        code = EDCORE_ERASE;
                } else {
#if BASE == 040
                        if (key >= 'a' && key <= 'z')
                                key -= 'a' - 'A';
#endif
                        if (key < 040 || key > MAX_PRINT)
                                return 0;
                        code = key - BASE;
                }
                goto edit;
        }
        move_cursor(line, words, target);
        return 0;

edit:
        /* Commit the edit before changing the terminal. The old prefix
         * remains valid, so moving left needs no old text copy.
         */
        if (EDIT(words, len, capacity, pos, code) != 0)
                return -1;
        move_cursor(line, words, pos);
        move_cursor(line, words, *len);
        if (code == EDCORE_ERASE) {
                (void)u_putc(line->fd, ' ');
                ++line->cursor;
                if (line->command && pos == *len && pos != 0U)
                        --pos;
        } else {
                ++pos;
        }
        move_cursor(line, words, pos);
        return 0;
}
