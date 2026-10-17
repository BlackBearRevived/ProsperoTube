// Every script in the classic browser (#4), on the pinned RmlUi with EVO's
// faces loaded as the app loads them (evo_rmlui_app.cpp), the CPU rasteriser,
// and native/afterglow/app/rml_fonts.cpp installed in front of RmlUi's font
// engine. A folder laid out like the console's /preinst/common/font stands in
// (this PC's fonts under the console's names, TUBE_TEXT_FONTS).
//
// Titles in every script are drawn: every letter has a glyph in a loaded face
// (EVO's or one the layer loaded when the script first appeared), each console
// font is loaded only once its script is on screen, Arabic is drawn in its
// joined forms and right-to-left text in visual order. `--without-layer` draws
// the same page as the app did before #4: Japanese, Chinese, Korean, Thai and
// Devanagari have no face.
//
//   test_classic_fonts <EVO fonts> <carried fonts> [--without-layer]
// SPDX-License-Identifier: GPL-3.0-or-later

#include <RmlUi/Core.h>
#include <RmlUi/Core/ElementText.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include "afterglow/app/rml_fonts.hpp"
#include "evo_rmlui_bundle.h"
#include "evo_rmlui_render.h"
#include "evo_rmlui_system.h"
#include "script_titles.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

const EvoRmlBundleFile *evo_rmlui_bundle_find(const std::string &) { return nullptr; }

namespace
{

std::vector<FT_Face> faces;
FT_Library library;

void add_face(const std::string &path)
{
    FT_Face face;
    assert(!FT_New_Face(library, path.c_str(), 0, &face));
    faces.push_back(face);
}

bool has_glyph(char32_t c)
{
    for (FT_Face face : faces)
        if (FT_Get_Char_Index(face, c))
            return true;
    return false;
}

std::u32string decode(const std::string &text)
{
    std::u32string out;
    for (std::size_t i = 0; i < text.size();)
    {
        const unsigned char lead = static_cast<unsigned char>(text[i]);
        const int length = lead < 0x80 ? 1 : lead >> 5 == 6 ? 2 : lead >> 4 == 14 ? 3 : 4;
        char32_t c = length == 1 ? lead : lead & (0xFF >> (length + 1));
        for (int k = 1; k < length; ++k)
            c = c << 6 | (static_cast<unsigned char>(text[i + k]) & 0x3F);
        out.push_back(c);
        i += length;
    }
    return out;
}

} // namespace

int main(int argc, char **argv)
{
    assert(argc == 3 || argc == 4);
    const std::filesystem::path evo_fonts(argv[1]);
    const bool layer = argc == 3;
    const int width = 1920, height = 1080;
    EvoSystemInterface system;
    EvoRenderInterface renderer(width, height);
    Rml::SetSystemInterface(&system);
    Rml::SetRenderInterface(&renderer);
    assert(Rml::Initialise());
    assert(!FT_Init_FreeType(&library));
    // The faces and their order are the app's (evo_rmlui_app.cpp).
    for (const char *name : {"LatoLatin-Regular.ttf", "LatoLatin-Bold.ttf", "Roboto-Regular.ttf", "Roboto-Bold.ttf", "Roboto-Medium.ttf",
                             "NotoSans-Regular.ttf", "NotoSans-Bold.ttf", "DejaVuSans.ttf", "DejaVuSans-Bold.ttf"})
    {
        assert(Rml::LoadFontFace((evo_fonts / name).string(), true));
        add_face((evo_fonts / name).string());
    }
    if (layer)
        tube_rml_fonts::install(std::string(argv[2]) + "/");
    assert(!layer || tube_rml_fonts::loaded().empty()); // nothing is read before a script appears

    Rml::Context *context = Rml::CreateContext("classic-fonts", {width, height});
    assert(context != nullptr);
    std::string rml = "<rml><head><style>body{font-family:LatoLatin;font-size:28px;width:1920px;height:1080px;color:white;}"
                      "div{display:block;height:40px;}</style></head><body>";
    for (std::size_t i = 0; i < sizeof script_titles::kTitles / sizeof script_titles::kTitles[0]; ++i)
        rml += "<div id=\"t" + std::to_string(i) + "\"></div>";
    rml += "</body></rml>";
    Rml::ElementDocument *document = context->LoadDocumentFromMemory(rml);
    assert(document != nullptr);
    document->Show();
    std::vector<uint32_t> frame(static_cast<std::size_t>(width) * height);
    renderer.SetFramebuffer(frame.data());

    // A page with Latin, Greek and Cyrillic only reads no console font.
    for (const script_titles::Title &title : script_titles::kTitles)
        if (!std::strcmp(title.script, "latin") || !std::strcmp(title.script, "cyrillic") || !std::strcmp(title.script, "greek"))
            document->GetElementById("t0")->SetInnerRML(title.text);
    context->Update();
    context->Render();
    assert(!layer || tube_rml_fonts::loaded().empty());

    int i = 0;
    for (const script_titles::Title &title : script_titles::kTitles)
        document->GetElementById("t" + std::to_string(i++))->SetInnerRML(title.text);
    context->Update();
    context->Render();
    if (layer)
        for (const std::string &path : tube_rml_fonts::loaded())
            add_face(path);

    int failures = 0;
    for (const script_titles::Title &title : script_titles::kTitles)
    {
        // What RmlUi is handed: the text in visual order and joined forms when the layer is in front.
        const std::string drawn = layer ? tube_rml_fonts::visual(title.text) : std::string(title.text);
        int missing = 0;
        for (const char32_t c : decode(drawn))
            missing += c > ' ' && !has_glyph(c);
        std::printf("%-10s %s (%d letters without a glyph)\n", title.script, missing ? "FAIL" : "ok", missing);
        failures += missing != 0;
    }
    if (!layer)
    {
        std::printf("%s: %d titles with letters RmlUi draws as boxes\n", failures ? "as before #4" : "unexpected", failures);
        return failures ? 1 : 0;
    }
    std::printf("loaded:");
    for (const std::string &path : tube_rml_fonts::loaded())
        std::printf(" %s", std::filesystem::path(path).filename().c_str());
    std::printf("\n");
    // Each console font once, and the carried face for Devanagari.
    assert(tube_rml_fonts::loaded().size() == 5);

    // Arabic in joined forms, right to left: "سلام" is drawn MEEM, the LAM-ALEF ligature, initial SEEN.
    const std::u32string salam = decode(tube_rml_fonts::visual("\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85"));
    assert(salam.size() == 3 || salam.size() == 4);
    assert((salam.front() == 0xFEE1 || salam.front() == 0xFEE2) && salam.back() == 0xFEB3);
    // Hebrew in visual order, digits left to right: "שלום 2026" is drawn "2026 םולש".
    assert(tube_rml_fonts::visual("\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d 2026") == "2026 \xd7\x9d\xd7\x95\xd7\x9c\xd7\xa9");
    assert(tube_rml_fonts::visual("Plain title 2026") == "Plain title 2026");
    if (failures != 0)
    {
        std::printf("FAIL: %d titles with letters no loaded face has\n", failures);
        return 1;
    }
    document->Close();
    Rml::Shutdown();
    std::printf("PASS: classic browser: %zu titles in every script with a glyph for every letter, console fonts loaded on first sight, "
                "Arabic joined and right-to-left text in visual order\n",
                sizeof script_titles::kTitles / sizeof script_titles::kTitles[0]);
    return 0;
}
