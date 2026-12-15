#ifndef DAIMOS_VOLUME_ID_H
#define DAIMOS_VOLUME_ID_H

/* One 36-bit word: four-second UTC slot since 2000-01-01, six-bit site.
 * Policy assigns unique sites and permits at most one allocation per slot
 * per site, including after clock changes or snapshot restoration.
 * No persistent or process-local allocator state. Zero is reserved.
 */
#define VOLUME_ID_MASK       0777777777777UL
#define VOLUME_ID_SLOT_MAX   07777777777UL
#define VOLUME_ID_TEXT_SIZE  10U /* XXXX-XXXX and terminating zero */

/* Convert Gregorian UTC or DAIMOS packed UTC to a 30-bit time slot. */
int volume_id_time(unsigned int year, unsigned int month,
    unsigned int day, unsigned int hour, unsigned int minute,
    unsigned int second, unsigned long *result);
int volume_id_clock(unsigned long utc, unsigned long *result);

/* Deterministic bijection, not an allocator or a uniqueness check.
 * Invalid arguments and reserved zero fail without changing output.
 */
int volume_id_generate(unsigned long slot, unsigned int site,
    unsigned long *id);

/* Canonical uppercase XXXX-XXXX. Decoder also accepts eight ungrouped
 * characters. CRC-4 is for transcription errors, not authentication.
 */
int volume_id_encode(unsigned long id, char text[VOLUME_ID_TEXT_SIZE]);
int volume_id_decode(const char *text, unsigned long *id);

#endif
