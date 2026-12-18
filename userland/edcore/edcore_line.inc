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

/* Find the next small-word start, or the end of the line. */
static unsigned int
next_word(const kword_t *words, unsigned int pos, unsigned int len,
    int change)
{
        int kind;

        if (pos < len) {
                kind = word_class(get_char(words, pos));
                while (pos < len && word_class(get_char(words, pos)) == kind)
                        ++pos;
                /* cw on nonblank text changes only that small word. */
                if (!change || kind == 0)
                        while (pos < len && word_class(get_char(words, pos)) == 0)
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
        unsigned int old=*len,target;

        if(UNDO_RESTORE(undo,words,len)!=0) return -1;
        move_cursor(line,words,0U);
        move_cursor(line,words,*len);
        while(line->cursor<old) {
                (void)u_putc(line->fd,' ');
                ++line->cursor;
        }
        target=undo->cursor;
        if(target>=*len) target=*len?*len-1U:0U;
        move_cursor(line,words,target);
        return 0;
}

int
KEY_UNDO(struct edcore_line *line, kword_t *words, unsigned int *len,
    unsigned int capacity, int key, struct edcore_undo *undo)
{
        unsigned int pos, end, old, target;
        int code, kind, pending;

        pos = line->cursor;
        old = *len;
        end = old;
        if (line->command && end != 0U)
                --end;
        target = pos;
        if (key == 033) {
                if (undo && undo->state==2) undo->state=1;
                if (!line->command) {
                        line->command = 1;
                        if (pos != 0U)
                                --target;
                }
                line->command = 1;
                move_cursor(line, words, target);
                return 0;
        }
        pending = line->command;
        if (pending > 1) {
                line->command = 1;
                if (pending == 'r') {
#if BASE == 040
                        if (key >= 'a' && key <= 'z')
                                key -= 'a' - 'A';
#endif
                        if (pos >= old || key < 040 || key > MAX_PRINT)
                                return -1;
                        if (key == get_char(words,pos)) return 0;
                        UNDO_SAVE(undo,words,old,line->cursor,0);
                        if (REPLACE(words, old, pos, key - BASE) != 0)
                                return -1;
                        (void)u_putc(line->fd, key);
                        (void)u_putc(line->fd, '\b');
                        return 0;
                }
                if (key != 'w')
                        return -1;
                target = next_word(words, pos, old, pending == 'c');
                goto erase_range;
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
                        target = next_word(words, pos, old, 0);
                        if (target > end)
                                target = end;
                        break;
                case 'e':
                        if (target < end)
                                ++target;
                        while (target < end &&
                            word_class(get_char(words, target)) == 0)
                                ++target;
                        if (target < end) {
                                kind = word_class(get_char(words, target));
                                while (target < end &&
                                    word_class(get_char(words, target + 1U)) == kind)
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
                        if (pos >= old)
                                return -1;
                        line->command = key;
                        return 0;
                case 'C':
                case 'D':
                        pending = key == 'C' ? 'c' : 'd';
                        target = old;
                        goto erase_range;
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
                /** @brief Reject an unsupported command-mode keystroke. */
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

/** @brief Commit a checked range deletion/change and redraw the surviving suffix once. */
erase_range:
        /* Copy the surviving suffix left once. Clear vacated fields;
         * preserve the untouched prefix and zero padding.
         * Redisplay the changed suffix once, not once per deleted char. */
        if (target < pos || target > old)
                return -1;
        if (target != pos) {
                UNDO_SAVE(undo,words,old,line->cursor,pending=='c');
                if (ERASE_RANGE(words, len, pos, target - pos) != 0)
                        return -1;
                move_cursor(line, words, *len);
                while (line->cursor < old) {
                        (void)u_putc(line->fd, ' ');
                        ++line->cursor;
                }
        }
        if (pending == 'c')
                line->command = 0;
        else if (pos == *len && pos != 0U)
                --pos;
        move_cursor(line, words, pos);
        return 0;

/** @brief Commit a single insertion or erasure with undo checkpoint before updating terminal display. */
edit:
        /* Commit the edit before changing the terminal. The old prefix
         * remains valid, so moving left needs no old text copy.
         */
        if (code==EDCORE_ERASE ? pos>=old : old==capacity) return -1;
        UNDO_SAVE(undo,words,old,line->cursor,!line->command);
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

/* Preserve the original no-undo entry point for query editors and other
 * callers that do not reserve a checkpoint. */
int
KEY(struct edcore_line *line,kword_t *words,unsigned int *len,
    unsigned int capacity,int key)
{
        return KEY_UNDO(line,words,len,capacity,key,0);
}
