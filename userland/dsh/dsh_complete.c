/* In-process completion: only one candidate and one common prefix are
 * retained. Never enter the executor or touch its shared input scratch. */
#include "dsh.h"
#if DSH_ENABLE_COMPLETION
#include "text.h"
#include "sixmd-desc.h"

/* /SYSTEM/MANUAL/COMMANDS, counted SIXBIT path. */
static kword_t command_index[] = {
        23U, 0176371636445UL, 0551755415665UL,
        0415417435755UL, 0554156446300UL
};

/* Return -1 on output error, 0 for no match, 1 for a match. Only
 * shorten the common prefix; never append into a truncated record. */
int
dsh_candidate(const struct dsh_s6 *word, const struct dsh_s6 *candidate,
    struct dsh_s6 *match, unsigned int start, int found, int directory)
{
        unsigned int i, j;

        if (candidate->len < word->len - start)
                return 0;
        i=word->len;
        if(!u_s6_match(candidate->words,0U,word->words,start,i-start))
                return 0;
        /* Never insert an unescaped shell operator, quote or expansion
         * character into an editor line. Literal prefixes can be quoted;
         * the suffix is deliberately safe in either quoting context. */
        if (match != 0) {
                /* Raw SIXBIT character set, split into 32-bit lanes. */
                static const kword_t unsafe[2]={033000003737UL,07000000000UL};
                unsigned int ch;
                for (j = word->len - start; j < candidate->len; ++j) {
                        ch=(unsigned int)(dsh_s6_get(candidate,j)-040);
                        if(unsafe[ch>>5] & (1UL<<(ch&31U))) return 0;
                }
        }
        if (match == 0) {
                for (j = 0U; j < start; ++j)
                        if (u_putc(1, dsh_s6_get(word, j)) != 0)
                                return -1;
                if (dsh_s6_put(1, candidate) != 0 ||
                    (directory && u_putc(1, '/') != 0) || u_crlf(1) != 0)
                        return -1;
        } else if (!found) {
                if (!start) {
                        (void)dsh_s6_copy(match, candidate);
                } else {
                        dsh_s6_clear(match);
                        if (dsh_s6_append_words(match, start, word->words) ||
                            dsh_s6_append_words(match, candidate->len, candidate->words))
                                return -1;
                }
        } else {
                while (i < match->len && i - start < candidate->len &&
                    dsh_s6_get(match, i) == dsh_s6_get(candidate, i - start))
                        ++i;
                match->len = i;
        }
        return 1;
}

/*
 * Stream the installed command index, matching counted names and returning
 * a common prefix or printing candidates.
 */
int
dsh_complete_command(const struct dsh_s6 *word, struct dsh_s6 *match)
{
        struct u_text_reader reader;
        struct vfs_stat st;
        struct dsh_s6 candidate;
        int fd, n, rc, found;

        if (dsys_stat(command_index, &st) != 0 || st.type != VFS_TYPE_REG)
                return 0;
        fd = dsh_fd_open(command_index, SYS_O_RDONLY);
        if (fd < 0)
                return 0;
        (void)u_text_open_fd(&reader, fd);
        found = 0;
        while ((n = u_text_getpacked(&reader, candidate.words,
            DSH_S6_MAX_WORDS)) >= 0) {
                if ((unsigned int)n > DSH_S6_MAX_CHARS) {
                        found = 0;
                        break;
                }
                candidate.len = (unsigned int)n;
                rc = dsh_candidate(word, &candidate, match, 0U, found, 0);
                if (rc < 0) {
                        found = 0;
                        break;
                }
                found |= rc;
        }
        if (dsh_fd_close(reader.fd) != 0)
                return 0;
        return n == U_TEXT_EOF && found;
}

/*
 * Enumerate a path's directory, filter entries by completion kind and match
 * the final component; close the owned descriptor.
 */
int
dsh_complete_path(unsigned int kind, const struct dsh_s6 *word, struct dsh_s6 *match)
{
        struct dsh_s6 candidate;
        /* The directory path is consumed before the first entry arrives. */
        union {
                kword_t path[U_PATH_WORDS];
                struct vfs_dirent entry;
        } dir;
        unsigned int slash;
        int fd, rc, accepted, found;

        slash = word->len;
        while (slash && dsh_s6_get(word, slash - 1U) != '/')
                --slash;
        if (!slash) {
                if (dsys_getcwd(dir.path, U_PATH_WORDS) != 0)
                        return 0;
        } else {
                dir.path[0]=slash==1U?1U:slash-1U;
                u_s6_slice(dir.path+1,word->words,0U,(unsigned int)dir.path[0]);
        }
        fd = dsh_fd_open(dir.path, SYS_O_RDONLY);
        if (fd < 0)
                return 0;
        found = 0;
        for (;;) {
                rc = dsys_dirread(fd, &dir.entry);
                if (rc <= 0) {
                        if (rc < 0) found = 0;
                        break;
                }
                if (kind == SCD_DIR && dir.entry.type != VFS_TYPE_DIR)
                        continue;
                if (kind == SCD_FILE && dir.entry.type != VFS_TYPE_DIR &&
                    dir.entry.type != VFS_TYPE_REG && dir.entry.type != VFS_TYPE_SYMLINK)
                        continue;
                if (kind == SCD_DEVICE && dir.entry.type != VFS_TYPE_DIR &&
                    dir.entry.type != VFS_TYPE_CHAR && dir.entry.type != VFS_TYPE_BLOCK &&
                    dir.entry.type != VFS_TYPE_MOUNTSRC)
                        continue;
                if (dir.entry.name.chars > DSH_S6_MAX_CHARS - slash ||
                    dir.entry.name.chars > VFS_NAME_MAX_CHARS)
                        continue;
                dsh_s6_clear(&candidate);
                if (dsh_s6_append_words(&candidate, dir.entry.name.chars,
                    dir.entry.name.words) != 0)
                        continue;
                accepted = dsh_candidate(word, &candidate, match, slash, found,
                    dir.entry.type == VFS_TYPE_DIR);
                if (accepted < 0) {
                        found = 0;
                        break;
                }
                found |= accepted;
        }
        return dsh_fd_close(fd) == 0 && found;
}

#endif
