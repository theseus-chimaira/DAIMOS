#ifndef DAIMOS_SIXMD_V1_H
#define DAIMOS_SIXMD_V1_H

#include "u.h"

/* Render one existing SIXMD source record to the selected descriptor. */
int sixmd_render_line_v1(int fd, const char *src);
/* Scan an existing S6REC manual bundle for a counted SIXBIT topic.
 * Return -1 if unavailable, 0 if found/rendered, 1 if not found or
 * output fails, 2 on malformed/truncated record. Short mode emits
 * identity, usage, OPTIONS and OPERANDS exactly as HELP did before.
 */
int sixmd_render_topic_v1(const char *path, const kword_t *topic,
    int fd, int short_help);

#endif
