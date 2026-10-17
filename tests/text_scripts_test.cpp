// ProsperoTube - every script with the fonts the app starts the text engine with (#4).
// Copyright (C) 2026 BlackBearReloaded
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The configuration of afterglow/text_setup.hpp, as the app builds it (Afterglow,
// and EVO's kit screens in the classic interface): the interface's faces, the
// faces the app carries (kCarriedFaces) and a folder laid out like the console's
// /preinst/common/font, its files played by this PC's fonts under the console's
// names. Titles in every script YouTube serves are drawn without a box, each by
// the face meant for it, and the startup log line names a face for every script.
// `--without-carried` starts the engine as the app did before #4: Devanagari
// (and, on a console, Hebrew) had no face and every letter was a box.
//
//   text_scripts_test <interface fonts> <EVO fonts> <carried fonts> <console folder> [--without-carried]

#include "afterglow/text_setup.hpp"
#include "script_titles.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

int main(int argc, char **argv)
{
    assert(argc == 5 || argc == 6);
    const std::string interface_fonts = argv[1], evo_fonts = argv[2], carried_fonts = argv[3];
    const bool carried = argc == 5;

    afterglow::TextSetup setup;
    setup.regular = interface_fonts + "/Inter-Regular.ttf";
    setup.semibold = interface_fonts + "/Inter-SemiBold.ttf";
    setup.display = interface_fonts + "/Montserrat-Medium.ttf";
    setup.mono = interface_fonts + "/DejaVuSansMono.ttf";
    for (const afterglow::CarriedFace &face : afterglow::kCarriedFaces)
    {
        if (!carried)
            break;
        // Where the app writes them from its bundle: DejaVu Sans is EVO's own asset, the others the repository's.
        const std::string folder = std::strcmp(face.asset, "DejaVuSans.ttf") == 0 ? evo_fonts : carried_fonts;
        setup.faces.push_back({folder + "/" + face.asset, 0, tube::text::FaceRole::other, false, 0});
    }
    setup.font_dirs = {argv[4]};
    std::string error;
    auto context = tube::text::Context::create(afterglow::text_config(setup), &error);
    assert(context && error.empty());

    int failures = 0;
    const struct
    {
        const char *script;
        const char *face; // the file that must draw its letters
    } kExpected[] = {
        {"japanese", "SSTJpPro-Regular.otf"}, {"chinese", "DFHEI5-SONY.ttf"},        {"korean", "YoonGothicProSIE760.otf"},
        {"thai", "SSTThai-Medium.otf"},       {"arabic", "SSTArabic-Medium.otf"},    {"hebrew", "DejaVuSans.ttf"},
        {"devanagari", "NotoSansDevanagari-Regular.ttf"},                         {"cyrillic", "Inter-Regular.ttf"},
        {"greek", "Inter-Regular.ttf"},       {"latin", "Inter-Regular.ttf"},
    };
    for (const script_titles::Title &title : script_titles::kTitles)
    {
        const std::string faces = context->faces_for(title.text);
        const bool drawn = context->can_draw(title.text);
        bool right_face = true;
        for (const auto &expected : kExpected)
            if (std::strcmp(expected.script, title.script) == 0)
                right_face = faces.find(expected.face) != std::string::npos;
        std::printf("%-10s %-4s %s\n", title.script, drawn && right_face ? "ok" : "FAIL", faces.c_str());
        failures += !drawn || !right_face || faces.find("none") != std::string::npos;
    }
    const std::string report = afterglow::script_report(*context);
    std::printf("text: scripts %s\n", report.c_str());
    failures += report.find("none") != std::string::npos;
    if (failures != 0)
    {
        std::printf("FAIL: %d titles or scripts without their face\n", failures);
        return 1;
    }
    std::printf("PASS: %zu titles in every script drawn by their faces with the app's fonts; every script has a face in the startup line\n",
                sizeof script_titles::kTitles / sizeof script_titles::kTitles[0]);
    return 0;
}
