#include "../audio_toc.h"

#include <assert.h>
#include <string.h>

static void put_entry(uint8_t *p, unsigned track, unsigned control,
                      unsigned minute, unsigned second, unsigned frame)
{
    memset(p, 0, 8);
    p[1] = (uint8_t)(0x10u | control); /* ADR=1, control flags */
    p[2] = (uint8_t)track;
    p[5] = (uint8_t)minute;
    p[6] = (uint8_t)second;
    p[7] = (uint8_t)frame;
}

int main(void)
{
    uint8_t toc[28] = {0};
    VibCdToc parsed;

    /* Two tracks: audio track 1, data track 2, then lead-out.
       The TOC reports absolute MSF including the 150-frame lead-in. */
    toc[0] = 0;
    toc[1] = 26; /* 28 response bytes, excluding the two-byte length field */
    toc[2] = 1;
    toc[3] = 2;
    put_entry(toc + 4, 1, 0, 0, 2, 0);   /* LBA 0 */
    put_entry(toc + 12, 2, 4, 0, 12, 0); /* LBA 750 */
    put_entry(toc + 20, 0xAA, 0, 0, 22, 0); /* LBA 1500 */

    assert(vib_cd_toc_response_length(toc) == sizeof toc);
    assert(vib_cd_toc_parse(&parsed, toc, sizeof toc));
    assert(parsed.count == 2);
    assert(parsed.tracks[0].number == 1);
    assert(parsed.tracks[0].start_lba == 0);
    assert(parsed.tracks[0].end_lba == 750);
    assert(parsed.tracks[0].is_audio);
    assert(parsed.tracks[1].number == 2);
    assert(parsed.tracks[1].start_lba == 750);
    assert(parsed.tracks[1].end_lba == 1500);
    assert(!parsed.tracks[1].is_audio);

    toc[3] = 100; /* invalid last track */
    assert(vib_cd_toc_response_length(toc) == 0);
    assert(!vib_cd_toc_parse(&parsed, toc, sizeof toc));

    toc[3] = 2;
    toc[20 + 2] = 0xAB; /* invalid lead-out descriptor */
    assert(!vib_cd_toc_parse(&parsed, toc, sizeof toc));

    return 0;
}
