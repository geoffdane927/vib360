#ifndef VIB360_AUDIO_TOC_H
#define VIB360_AUDIO_TOC_H

#ifndef __cplusplus
#ifndef __cplusplus
#include <stdbool.h>
#endif
#endif
#include <stddef.h>
#include <stdint.h>

enum {
    VIB_CD_MAX_TRACKS = 99,
    VIB_CD_TOC_MAX_BYTES = 804,
    VIB_CD_FRAMES_PER_SECOND = 75,
    VIB_CD_LEAD_IN_FRAMES = 150
};

typedef struct {
    uint32_t start_lba;
    uint32_t end_lba;
    uint8_t number;
    bool is_audio;
} VibCdTrack;

typedef struct {
    VibCdTrack tracks[VIB_CD_MAX_TRACKS];
    size_t count;
} VibCdToc;

/* Returns the exact response length implied by a 4-byte READ TOC header,
   or zero when the header is malformed. */
size_t vib_cd_toc_response_length(const uint8_t header[4]);

/* Parses a standard MSF-format READ TOC response. Track end LBAs are
   exclusive; the lead-out descriptor supplies the final track's end. */
bool vib_cd_toc_parse(VibCdToc *out, const uint8_t *response, size_t length);

#endif
