// ProsperoTube Afterglow - which fonts the text engine reads, and the log line that says what they draw.
// Copyright (C) 2026 BlackBearReloaded
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Kept apart from text_engine.hpp (which needs the kit) so that the engine's
// host tests check the very configuration the app starts with.
//
// The faces, in the order a cluster asks them (docs/afterglow/TEXT.md, section
// 4): the interface's four (Latin, Greek, Cyrillic), the faces the app carries
// for scripts no console font has (kCarriedFaces), then the console's own files
// in /preinst/common/font by the names its other apps read (Japanese, Chinese,
// Korean, Thai, Arabic, and SST for Latin) and every other font file there.

#pragma once

#include "tube_text.hpp"

#include <string>
#include <vector>

namespace afterglow
{

struct TextSetup
{
    // The faces the approved boards used, as font files: Latin, Greek and
    // Cyrillic are drawn with them.
    std::string regular;  // Inter Regular
    std::string semibold; // Inter SemiBold
    std::string display;  // Montserrat Medium
    std::string mono;     // DejaVu Sans Mono
    // Every other script: folders whose known fonts are found by name (the
    // console's /preinst/common/font) and faces named outright (the faces the
    // app carries, the host's stand-ins), asked in this order.
    std::vector<std::string> font_dirs;
    std::vector<tube::text::FaceSpec> faces;
    std::string language;     // the interface language ("ja-JP"): which Han forms are preferred
    float pixel_scale = 1.0f; // output pixels per virtual pixel: 1 at 1080p, 2 at 4K
    int page_size = 2048;     // one page of the glyph atlas, pixels a side
    int max_pages = 2;
};

// Faces the app carries for scripts the console has no font for (#4). Asset names in the app's
// bundle ("fonts/<name>"); written to the data folder once, as the interface's own faces are.
struct CarriedFace
{
    const char *asset;
    const char *scripts;
};
inline constexpr CarriedFace kCarriedFaces[] = {
    {"DejaVuSans.ttf", "Hebrew, Armenian, Georgian"}, // EVO's own asset (the classic browser's fallback)
    {"NotoSansDevanagari-Regular.ttf", "Devanagari"}, // native/fonts, SIL OFL 1.1
};

inline tube::text::Config text_config(const TextSetup &setup)
{
    using tube::text::FaceRole;
    tube::text::Config config;
    // The interface faces first: line metrics come from the first Latin face.
    if (!setup.regular.empty())
        config.faces.push_back({setup.regular, 0, FaceRole::latin, false, 0});
    if (!setup.semibold.empty())
        config.faces.push_back({setup.semibold, 0, FaceRole::latin, true, 0});
    if (!setup.display.empty())
        config.faces.push_back({setup.display, 0, FaceRole::latin, false, 1});
    if (!setup.mono.empty())
        config.faces.push_back({setup.mono, 0, FaceRole::latin, false, 2});
    for (const tube::text::FaceSpec &face : setup.faces)
        config.faces.push_back(face);
    config.font_dirs = setup.font_dirs;
    config.discover = !setup.font_dirs.empty();
    config.language = setup.language;
    config.pixel_scale = setup.pixel_scale;
    config.page_size = setup.page_size;
    config.max_pages = setup.max_pages;
    config.emoji = tube::text::EmojiPolicy::strip;
    return config;
}

// "latin=Inter-Regular.ttf japanese=SSTJpPro-Regular.otf ... devanagari=none": for a sample of
// each script, the font files that draw it. Opens the faces those samples need. Font file names
// only: nothing of what the user watches or types.
inline std::string script_report(tube::text::Context &context)
{
    static const struct
    {
        const char *script;
        const char *sample;
    } kSamples[] = {
        {"latin", "Aa"},
        {"greek", "\xce\xa9\xcf\x89"},                             // Ωω
        {"cyrillic", "\xd0\x96\xd0\xb6"},                          // Жж
        {"japanese", "\xe3\x81\x82\xe3\x82\xa2"},                  // あア
        {"han", "\xe4\xb8\xad\xe6\x96\x87"},                       // 中文
        {"korean", "\xed\x95\x9c\xea\xb8\x80"},                    // 한글
        {"thai", "\xe0\xb9\x84\xe0\xb8\x97\xe0\xb8\xa2"},          // ไทย
        {"arabic", "\xd8\xb9\xd8\xb1\xd8\xa8\xd9\x8a"},            // عربي
        {"hebrew", "\xd7\xa2\xd7\x91\xd7\xa8\xd7\x99\xd7\xaa"},    // עברית
        {"devanagari", "\xe0\xa4\xb9\xe0\xa4\xbf\xe0\xa4\xa8\xe0\xa5\x8d\xe0\xa4\xa6\xe0\xa5\x80"}, // हिन्दी
    };
    std::string line;
    for (const auto &sample : kSamples)
        line += std::string(line.empty() ? "" : " ") + sample.script + "=" + context.faces_for(sample.sample);
    return line;
}

} // namespace afterglow
