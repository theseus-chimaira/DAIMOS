/* Shared line editing and transcript redisplay. The terminal need only
 * accept printable characters and backspace; no full screen shadow.
 */
static int
get_code(const kword_t *words, unsigned int pos)
{
        int p = (int)pos;
        return (int)((words[p / SLOTS] >>
            (36 - BITS * (p % SLOTS + 1))) & ((1L << BITS) - 1L));
}

static void
move_cursor(struct edcore_line *line, const kword_t *words, int to)
{
        while ((int)line->cursor > to) {
                (void)u_putc(line->fd, '\b');
                --line->cursor;
        }
        while ((int)line->cursor < to) {
                (void)u_putc(line->fd, get_code(words, line->cursor) + BASE);
                ++line->cursor;
        }
}

/* VI small-word classes: whitespace, identifiers and punctuation. */
static int
word_at(const kword_t *words, int pos)
{
        int ch = get_code(words, pos);
        int letter = BASE == 040 ? ch : ch & ~040;

        if (ch == ' ' - BASE || (BASE == 0 && ch == '\t'))
                return 0;
        if ((letter >= 'A' - BASE && letter <= 'Z' - BASE) ||
            (ch >= '0' - BASE && ch <= '9' - BASE) || ch == '_' - BASE)
                return 1;
        return 2;
}

/* Find the next small-word start, or the end of the line. */
static int
next_word(const kword_t *words, int pos, int len,
    int change)
{
        int kind;

        if (pos < len) {
                kind = word_at(words, pos);
                do {
                        ++pos;
                } while (pos < len && word_at(words, pos) == kind);
                /* cw on nonblank text changes only that small word. */
                if (!change && kind != 0)
                        while (pos < len && word_at(words, pos) == 0)
                                ++pos;
        }
        return pos;
}

/* Restore via the display-independent packed library, then repaint.
 * Moving left only emits backspaces, so the old text is not needed. */
static int
restore(struct edcore_undo *undo,struct edcore_line *line,
    kword_t *words,unsigned int *len)
{
        int old=*len,target;

        if(UNDO_RESTORE(undo,words,len)!=0) return -1;
        move_cursor(line,words,0);
        move_cursor(line,words,*len);
        while((int)line->cursor<old) {
                (void)u_putc(line->fd,' ');
                ++line->cursor;
        }
        target=undo->cursor;
        if(target>=(int)*len) target=*len?*len-1:0;
        move_cursor(line,words,target);
        return 0;
}

int
KEY_UNDO(struct edcore_line *line, kword_t *words, unsigned int *len,
    unsigned int capacity, int key, struct edcore_undo *undo)
{
        int pos, end, target;
        int code, kind;

        pos = line->cursor;
        /* Packed line lengths and capacities are bounded to 18 bits.
         * Validate once; only insertion can consume extra capacity. */
        if (*len > capacity || (capacity & ~0777777U) != 0)
                return -1;
        target = pos;
        if (key == 033) {
                if (undo && undo->state==2) undo->state=1;
                if (!line->command && pos != 0)
                        --target;
                line->command = 1;
                move_cursor(line, words, target);
                return 0;
        }
        if (line->command > 1) {
                int pending = line->command;

                line->command = 1;
                if (pending == 'r') {
#if BASE == 040
                        if (key >= 'a' && key <= 'z')
                                key -= 'a' - 'A';
#endif
                        if (pos >= (int)*len || key < 040 || key > MAX_PRINT)
                                return -1;
                        if (key - BASE == get_code(words,pos)) return 0;
                        UNDO_SAVE(undo,words,(int)*len,line->cursor,0);
                        if (REPLACE(words, (int)*len, pos, key - BASE) != 0)
                                return -1;
                        (void)u_putc(line->fd, key);
                        (void)u_putc(line->fd, '\b');
                        return 0;
                }
                if (key != 'w')
                        return -1;
                key = pending;
                target = next_word(words, pos, (int)*len, key == 'c');
                goto erase_range;
        }
        end = (int)*len;
        if (key == 002 || (line->command && key == 'h')) {
                if (pos != 0)
                        --target;
        } else if (key == 006 || (line->command && key == 'l')) {
                if (pos + (line->command != 0) < end)
                        ++target;
        } else if (line->command) {
                switch (key) {
                case '0':
                        target = 0;
                        break;
                case 'I':
                        target = 0;
                        while (target < end &&
                            word_at(words, target) == 0)
                                ++target;
                        goto insert_mode;
                case '$':
                        target = end != 0 ? end - 1 : 0;
                        break;
                case 'A':
                        target = end;
                        goto insert_mode;
                case 'a':
                        if (end != 0)
                                ++target;
                        /* FALLTHROUGH */
                case 'i':
insert_mode:
                        line->command = 0;
                        break;
                case 'w':
                        target = next_word(words, pos, end, 0);
                        if (target >= end && end != 0)
                                target = end - 1;
                        break;
                case 'e':
                        --end;
                        if (target < end)
                                ++target;
                        while (target < end &&
                            word_at(words, target) == 0)
                                ++target;
                        if (target < end) {
                                kind = word_at(words, target);
                                while (target < end &&
                                    word_at(words, target + 1) == kind)
                                        ++target;
                        }
                        break;
                /* Navigation is a caller request, not a text mutation.
                 * The same actions can navigate document lines in VI. */
                case 'k': return EDCORE_NAV_PREVIOUS;
                case 'j': return EDCORE_NAV_NEXT;
                case '/': return EDCORE_SEARCH_BACK;
                case '?': return EDCORE_SEARCH_FORWARD;
                case 'n': return EDCORE_SEARCH_REPEAT;
                case 'u': return restore(undo,line,words,len);
                case 'r':
                case 'c':
                case 'd':
                        if (pos >= end)
                                return -1;
                        line->command = key;
                        return 0;
                case 'C':
                case 'D':
                        key = key == 'C' ? 'c' : 'd';
                        target = end;
                        goto erase_range;
                case 'b':
                        if (target != 0) {
                                --target;
                                while (target != 0 &&
                                    word_at(words, target) == 0)
                                        --target;
                                kind = word_at(words, target);
                                while (target != 0 &&
                                    word_at(words, target - 1) == kind)
                                        --target;
                        }
                        break;
                case 'X':
                        if (pos == 0)
                                return -1;
                        --pos;
                        goto erase_char;
                case 'x':
                        goto erase_char;
                /** @brief Reject an unsupported command-mode keystroke. */
                default:
                        return -1;
                }
        } else {
                if (key == 010 || key == 0177) {
                        if (pos == 0)
                                return 0;
                        --pos;
                        goto erase_char;
                } else {
#if BASE == 040
                        if (key >= 'a' && key <= 'z')
                                key -= 'a' - 'A';
#endif
                        if (key < 040 || key > MAX_PRINT)
                                return 0;
                        if ((unsigned int)end == capacity)
                                return -1;
                        code = key - BASE;
                }
                goto edit;
        }
        move_cursor(line, words, target);
        return 0;

/** @brief Commit a checked range deletion/change and redraw the surviving suffix once. */
erase_range:
        {
                int old = *len;
                /* Copy the surviving suffix left once. Clear vacated fields;
                 * preserve the untouched prefix and zero padding.
                 * Redisplay the changed suffix once, not once per deleted char. */
                if (target < pos || target > old)
                        return -1;
                if (target != pos) {
                        UNDO_SAVE(undo,words,old,line->cursor,key=='c');
                        if (ERASE_RANGE(words, len, pos, target - pos) != 0)
                                return -1;
                        move_cursor(line, words, *len);
                        while ((int)line->cursor < old) {
                                (void)u_putc(line->fd, ' ');
                                ++line->cursor;
                        }
                }
                if (key == 'c')
                        line->command = 0;
                else if (pos == (int)*len && pos != 0)
                        --pos;
                move_cursor(line, words, pos);
                return 0;

        }

/* Single-character edits share a checkpoint and redisplay path. */
erase_char:
        if (pos >= end)
                return -1;
        code = EDCORE_ERASE;
edit:
        {
                int old = *len;
                /* Commit the edit before changing the terminal. The old prefix
                 * remains valid, so moving left needs no old text copy.
                 */
                UNDO_SAVE(undo,words,old,line->cursor,!line->command);
                /* An insertion needs exactly one additional slot; erasure
                 * cannot grow the buffer. Do not retain capacity across save. */
                if (EDIT(words, len, old + (code != EDCORE_ERASE), pos, code) != 0)
                        return -1;
                move_cursor(line, words, pos);
                move_cursor(line, words, *len);
                if (code == EDCORE_ERASE) {
                        (void)u_putc(line->fd, ' ');
                        ++line->cursor;
                        if (line->command && pos == (int)*len && pos != 0)
                                --pos;
                } else {
                        ++pos;
                }
                move_cursor(line, words, pos);
                return 0;
        }
}

/* Preserve the original no-undo entry point for query editors and other
 * callers that do not reserve a checkpoint. */
int
KEY(struct edcore_line *line,kword_t *words,unsigned int *len,
    unsigned int capacity,int key)
{
        return KEY_UNDO(line,words,len,capacity,key,0);
}
