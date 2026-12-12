#include "audio_toc.h"

size_t vib_cd_toc_response_length(const uint8_t header[4])
{
    unsigned first, last;
    size_t declared;

    if (header == NULL)
        return 0;

    first = header[2];
    last = header[3];
    if (first == 0 || last < first || last > VIB_CD_MAX_TRACKS)
        return 0;

    declared = (((size_t)header[0] << 8) | header[1]) + 2u;
    if (declared != 4u + 8u * ((size_t)(last - first) + 2u))
        return 0;

    return declared;
}

bool vib_cd_toc_parse(VibCdToc *out, const uint8_t *response, size_t length)
{
    size_t expected, track_count, i;
    uint32_t previous_frames = 0;

    if (out == NULL)
        return false;
    out->count = 0;

    if (response == NULL || length < 4 || length > VIB_CD_TOC_MAX_BYTES)
        return false;

    expected = vib_cd_toc_response_length(response);
    if (expected == 0 || expected != length)
        return false;

    track_count = (size_t)response[3] - response[2] + 1u;

    for (i = 0; i <= track_count; ++i) {
        const uint8_t *entry = response + 4u + i * 8u;
        const unsigned expected_track = (i == track_count) ? 0xAAu : response[2] + (unsigned)i;
        const unsigned control = entry[1] & 0x0Fu;
        const unsigned minute = entry[5];
        const unsigned second = entry[6];
        const unsigned frame = entry[7];
        uint32_t absolute_frames;

        /* READ TOC format 0, MSF addresses. ADR must be 1 and the final
           descriptor must be the lead-out track (0xAA). */
        if (entry[2] != expected_track || (entry[1] >> 4) != 1u ||
            entry[4] != 0 || minute > 99u || second >= 60u || frame >= 75u)
            return false;

        absolute_frames = (uint32_t)((minute * 60u + second) * 75u + frame);
        if (absolute_frames < VIB_CD_LEAD_IN_FRAMES ||
            (i != 0 && absolute_frames <= previous_frames))
            return false;

        if (i != 0)
            out->tracks[i - 1u].end_lba = absolute_frames - VIB_CD_LEAD_IN_FRAMES;

        if (i < track_count) {
            VibCdTrack *track = &out->tracks[i];
            track->number = (uint8_t)expected_track;
            track->start_lba = absolute_frames - VIB_CD_LEAD_IN_FRAMES;
            track->is_audio = (control & 0x04u) == 0;
        }
        previous_frames = absolute_frames;
    }

    out->count = track_count;
    return true;
}
