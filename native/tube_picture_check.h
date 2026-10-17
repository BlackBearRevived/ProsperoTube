/* ProsperoTube - whether the bytes of a picture arrived whole.
 * Copyright (C) 2026 BlackBearReloaded
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * A JPEG, PNG or WebP cut short (a connection that ended early, a cache file
 * whose write a closed app or a crash interrupted) still "decodes": FFmpeg's
 * and stb_image's decoders conceal what is missing and hand back a picture
 * whose lower part is whatever the frame buffer held before, which on the
 * console is a scrambled, colourful tile. Both interfaces ask this first and
 * give such a picture up instead of drawing it.
 *
 * JPEG: an end-of-image marker in the last 64 bytes (inside the entropy-coded
 * data 0xFF is always followed by 0x00 or a restart marker, so FF D9 is the
 * end). PNG: the IEND chunk in the last 64 bytes. WebP: as many bytes as the
 * RIFF header promises. Anything else: not judged here (the decoders refuse
 * what they do not know). */
#ifndef TUBE_PICTURE_CHECK_H
#define TUBE_PICTURE_CHECK_H

#include <stddef.h>
#include <string.h>

static inline int tube_picture_complete(const void *data, size_t size)
{
    const unsigned char *b = (const unsigned char *)data;
    size_t i, from;
    if (b == NULL || size < 12)
        return 0;
    from = size > 64 ? size - 64 : 0;
    if (b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF)
    {
        for (i = size - 1; i >= 3 && i > from; --i)
            if (b[i - 1] == 0xFF && b[i] == 0xD9)
                return 1;
        return 0;
    }
    if (memcmp(b, "\x89PNG\r\n\x1a\n", 8) == 0)
    {
        for (i = size - 4; i >= 8 && i >= from; --i)
            if (memcmp(b + i, "IEND", 4) == 0)
                return 1;
        return 0;
    }
    if (memcmp(b, "RIFF", 4) == 0 && memcmp(b + 8, "WEBP", 4) == 0)
    {
        const size_t promised = (size_t)b[4] | (size_t)b[5] << 8 | (size_t)b[6] << 16 | (size_t)b[7] << 24;
        return promised >= 4 && size - 8 >= promised;
    }
    return 1;
}

#endif
