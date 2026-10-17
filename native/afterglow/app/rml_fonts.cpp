// ProsperoTube - every script in the classic browser (#4). See rml_fonts.hpp.
// Copyright (C) 2026 BlackBearReloaded
// SPDX-License-Identifier: GPL-3.0-or-later

#include "afterglow/app/rml_fonts.hpp"

#include <RmlUi/Core.h>
#include <RmlUi/Core/FontEngineInterface.h>

#include <fribidi.h>

#include <dirent.h>
#include <sys/stat.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" const char *tube_i18n_language(void) __attribute__((weak));
extern "C" void evo_boot_log(const char *fmt, ...) __attribute__((weak));

namespace tube_rml_fonts
{

namespace
{

void say(const char *format, ...)
{
    char line[560];
    va_list list;
    va_start(list, format);
    std::vsnprintf(line, sizeof line, format, list);
    va_end(list);
    if (evo_boot_log)
        evo_boot_log("classic fonts: %s", line);
    else
        std::fprintf(stderr, "classic fonts: %s\n", line);
}

// What a text needs that EVO's faces do not have.
enum : unsigned
{
    kKana = 1u << 0,
    kHan = 1u << 1,
    kHangul = 1u << 2,
    kThai = 1u << 3,
    kDevanagari = 1u << 4,
    kRightToLeft = 1u << 5, // not a face: the text goes through FriBidi
};

unsigned script_of(char32_t c)
{
    if (c < 0x0590)
        return 0;
    if (c <= 0x08FF || (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFC))
        return kRightToLeft;
    if ((c >= 0x0900 && c <= 0x097F) || (c >= 0xA8E0 && c <= 0xA8FF))
        return kDevanagari;
    if (c >= 0x0E00 && c <= 0x0E7F)
        return kThai;
    if ((c >= 0x1100 && c <= 0x11FF) || (c >= 0x3130 && c <= 0x318F) || (c >= 0xA960 && c <= 0xA97F) ||
        (c >= 0xAC00 && c <= 0xD7FF) || (c >= 0xFFA0 && c <= 0xFFDC))
        return kHangul;
    if ((c >= 0x3040 && c <= 0x30FF) || (c >= 0x31F0 && c <= 0x31FF) || (c >= 0xFF66 && c <= 0xFF9F))
        return kKana;
    // Ideographs, and the punctuation, brackets and full-width forms that only CJK faces carry.
    if ((c >= 0x2E80 && c <= 0x2FDF) || (c >= 0x3000 && c <= 0x303F) || (c >= 0x3190 && c <= 0x31EF) ||
        (c >= 0x3200 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF) ||
        (c >= 0xFE30 && c <= 0xFE4F) || (c >= 0xFF00 && c <= 0xFF65) || (c >= 0x20000 && c <= 0x3FFFF))
        return kHan;
    return 0;
}

// Strict enough for text RmlUi already accepted; an ill-formed byte is skipped.
std::u32string decode(Rml::StringView text)
{
    std::u32string out;
    const auto *p = reinterpret_cast<const unsigned char *>(text.begin());
    const auto *end = reinterpret_cast<const unsigned char *>(text.end());
    while (p < end)
    {
        const unsigned char lead = *p;
        const int length = lead < 0x80 ? 1 : (lead >> 5) == 6 ? 2 : (lead >> 4) == 14 ? 3 : (lead >> 3) == 30 ? 4 : 0;
        if (length == 0 || end - p < length)
        {
            ++p;
            continue;
        }
        char32_t c = length == 1 ? lead : lead & (0xFF >> (length + 1));
        for (int k = 1; k < length; ++k)
            c = (c << 6) | (p[k] & 0x3F);
        out.push_back(c);
        p += length;
    }
    return out;
}

void encode(char32_t c, std::string *out)
{
    if (c < 0x80)
        out->push_back(static_cast<char>(c));
    else if (c < 0x800)
    {
        out->push_back(static_cast<char>(0xC0 | (c >> 6)));
        out->push_back(static_cast<char>(0x80 | (c & 0x3F)));
    }
    else if (c < 0x10000)
    {
        out->push_back(static_cast<char>(0xE0 | (c >> 12)));
        out->push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
        out->push_back(static_cast<char>(0x80 | (c & 0x3F)));
    }
    else
    {
        out->push_back(static_cast<char>(0xF0 | (c >> 18)));
        out->push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3F)));
        out->push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
        out->push_back(static_cast<char>(0x80 | (c & 0x3F)));
    }
}

unsigned scripts_of(Rml::StringView text)
{
    unsigned mask = 0;
    for (const char *p = text.begin(); p < text.end(); ++p)
    {
        if (static_cast<unsigned char>(*p) >= 0xD6) // U+0590 and above start with 0xD6 or more
        {
            for (const char32_t c : decode(text))
                mask |= script_of(c);
            break;
        }
    }
    return mask;
}

// The fonts, by the names native/text reads (tube_text_fonts.cpp) and the family's other apps.
struct Group
{
    const char *script;
    bool app; // a face the app carries, else one of the console's
    const char *files[4];
    int state = 0; // 0 not asked yet, 1 loaded, 2 none found or refused
    std::string found;
};
Group g_groups[] = {
    {"japanese", false, {"SSTJpPro-Regular.otf", "SIE-RDC-Pr5N-M-JPN.otf", "SCE-RDC-R-JPN.otf", nullptr}},
    {"chinese", false, {"DFHEI5-SONY.ttf", nullptr, nullptr, nullptr}},
    {"korean", false, {"YoonGothicProSIE760.otf", "SCEPS4Yoongd-Medium.otf", nullptr, nullptr}},
    {"thai", false, {"SSTThai-Medium.otf", "SSTThai-Roman.otf", nullptr, nullptr}},
    {"devanagari", true, {"NotoSansDevanagari-Regular.ttf", nullptr, nullptr, nullptr}},
};
enum
{
    kJapanese,
    kChinese,
    kKorean,
    kThaiGroup,
    kDevanagariGroup,
};

std::vector<std::string> console_folders()
{
    std::vector<std::string> folders;
    if (const char *own = std::getenv("TUBE_TEXT_FONTS"); own != nullptr && *own != '\0')
        folders.emplace_back(own);
    folders.emplace_back("/preinst/common/font");
    return folders;
}

bool readable(const std::string &path, long *size)
{
    struct stat info;
    if (::stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
        return false;
    *size = static_cast<long>(info.st_size);
    return true;
}

class Engine final : public Rml::FontEngineInterface
{
  public:
    void reset(Rml::FontEngineInterface *inner, const std::string &app_fonts)
    {
        inner_ = inner;
        app_fonts_ = app_fonts;
        handled_ = 0;
        loaded_.clear();
        for (Group &group : g_groups)
        {
            group.state = 0;
            group.found.clear();
            for (const char *const *name = group.files; name < group.files + 4 && *name != nullptr; ++name)
            {
                long size = 0;
                if (group.app)
                {
                    // The app's bundle cannot be listed: a carried face is taken as there and tried when needed.
                    const std::string path = app_fonts_ + *name;
                    if (app_fonts_.rfind("/app0/", 0) == 0 || readable(path, &size))
                    {
                        group.found = path;
                        break;
                    }
                    continue;
                }
                for (const std::string &folder : console_folders())
                {
                    if (readable(folder + "/" + *name, &size))
                    {
                        group.found = folder + "/" + *name;
                        break;
                    }
                }
                if (!group.found.empty())
                    break;
            }
        }
    }
    const std::vector<std::string> &loaded() const
    {
        return loaded_;
    }

    void Initialize() override
    {
        inner_->Initialize();
    }
    void Shutdown() override
    {
        inner_->Shutdown();
    }
    bool LoadFontFace(const Rml::String &file_name, int face_index, bool fallback_face, Rml::Style::FontWeight weight) override
    {
        return inner_->LoadFontFace(file_name, face_index, fallback_face, weight);
    }
    bool LoadFontFace(Rml::Span<const Rml::byte> data, int face_index, const Rml::String &family, Rml::Style::FontStyle style,
                      Rml::Style::FontWeight weight, bool fallback_face) override
    {
        return inner_->LoadFontFace(data, face_index, family, style, weight, fallback_face);
    }
    Rml::FontFaceHandle GetFontFaceHandle(const Rml::String &family, Rml::Style::FontStyle style, Rml::Style::FontWeight weight,
                                          int size) override
    {
        return inner_->GetFontFaceHandle(family, style, weight, size);
    }
    Rml::FontEffectsHandle PrepareFontEffects(Rml::FontFaceHandle handle, const Rml::FontEffectList &font_effects) override
    {
        return inner_->PrepareFontEffects(handle, font_effects);
    }
    const Rml::FontMetrics &GetFontMetrics(Rml::FontFaceHandle handle) override
    {
        return inner_->GetFontMetrics(handle);
    }
    int GetStringWidth(Rml::FontFaceHandle handle, Rml::StringView string, const Rml::TextShapingContext &context,
                       Rml::Character prior_character) override
    {
        if (!(prepare(string) & kRightToLeft))
            return inner_->GetStringWidth(handle, string, context, prior_character);
        const std::string shown = visual_of(string);
        return inner_->GetStringWidth(handle, Rml::StringView(shown), context, prior_character);
    }
    int GenerateString(Rml::RenderManager &render_manager, Rml::FontFaceHandle face_handle, Rml::FontEffectsHandle font_effects_handle,
                       Rml::StringView string, Rml::Vector2f position, Rml::ColourbPremultiplied colour, float opacity,
                       const Rml::TextShapingContext &context, Rml::TexturedMeshList &mesh_list) override
    {
        if (!(prepare(string) & kRightToLeft))
            return inner_->GenerateString(render_manager, face_handle, font_effects_handle, string, position, colour, opacity, context,
                                          mesh_list);
        const std::string shown = visual_of(string);
        return inner_->GenerateString(render_manager, face_handle, font_effects_handle, Rml::StringView(shown), position, colour, opacity,
                                      context, mesh_list);
    }
    int GetVersion(Rml::FontFaceHandle handle) override
    {
        return inner_->GetVersion(handle);
    }
    void ReleaseFontResources() override
    {
        inner_->ReleaseFontResources();
    }

    static std::string visual_of(Rml::StringView text)
    {
        std::u32string logical = decode(text);
        if (logical.empty())
            return std::string(text.begin(), text.end());
        std::vector<FriBidiChar> shown(logical.size() + 1, 0);
        FriBidiParType base = FRIBIDI_PAR_ON;
        static_assert(sizeof(FriBidiChar) == sizeof(char32_t), "FriBidi reads the code points in place");
        if (fribidi_log2vis(reinterpret_cast<const FriBidiChar *>(logical.data()), static_cast<FriBidiStrIndex>(logical.size()), &base,
                            shown.data(), nullptr, nullptr, nullptr) == 0)
            return std::string(text.begin(), text.end());
        std::string out;
        out.reserve(text.size() + 8);
        for (std::size_t i = 0; i < logical.size(); ++i)
        {
            const char32_t c = shown[i];
            // What a ligature leaves behind, and marks that only steer the algorithm, draw nothing.
            if (c == 0xFEFF || c == 0x200E || c == 0x200F || (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069))
                continue;
            encode(c, &out);
        }
        return out;
    }

  private:
    // The faces the text needs, loaded the first time; what is left for FriBidi to do.
    unsigned prepare(Rml::StringView text)
    {
        const unsigned mask = scripts_of(text);
        const unsigned faces = mask & ~kRightToLeft & ~handled_;
        if (faces != 0)
        {
            handled_ |= faces;
            if (faces & kKana)
                load(kJapanese);
            if (faces & kHangul)
                load(kKorean);
            if (faces & kThai)
                load(kThaiGroup);
            if (faces & kDevanagari)
                load(kDevanagariGroup);
            if (faces & kHan)
            {
                // Ideographs alone: the forms of the interface language first.
                const char *language = tube_i18n_language ? tube_i18n_language() : "";
                if (language == nullptr)
                    language = "";
                if (std::strncmp(language, "ja", 2) == 0)
                {
                    load(kJapanese);
                    load(kChinese);
                }
                else if (std::strncmp(language, "ko", 2) == 0)
                {
                    load(kKorean);
                    load(kChinese);
                }
                else
                {
                    load(kChinese);
                    load(kJapanese);
                }
            }
        }
        return mask;
    }

    void load(int index)
    {
        Group &group = g_groups[index];
        if (group.state != 0)
            return;
        group.state = 2;
        if (group.found.empty())
        {
            say("no font for %s", group.script);
            return;
        }
        if (!inner_->LoadFontFace(group.found, 0, true, Rml::Style::FontWeight::Auto))
        {
            say("%s refused for %s", group.found.c_str() + (group.found.rfind('/') + 1), group.script);
            return;
        }
        group.state = 1;
        loaded_.push_back(group.found);
        long size = 0;
        readable(group.found, &size);
        say("loaded %s for %s (%ld bytes)", group.found.c_str() + (group.found.rfind('/') + 1), group.script, size);
    }

    Rml::FontEngineInterface *inner_ = nullptr;
    std::string app_fonts_;
    unsigned handled_ = 0;
    std::vector<std::string> loaded_;
};

Engine g_engine;

} // namespace

void install(const std::string &app_fonts)
{
    Rml::FontEngineInterface *current = Rml::GetFontEngineInterface();
    if (current == nullptr || current == &g_engine)
        return;
    g_engine.reset(current, app_fonts);
    Rml::SetFontEngineInterface(&g_engine);
    // What only a console can show: can the app list its font folder, and which files serve which script.
    std::string folders;
    for (const std::string &folder : console_folders())
    {
        int fonts = -1;
        if (DIR *dir = ::opendir(folder.c_str()); dir != nullptr)
        {
            fonts = 0;
            while (const dirent *entry = ::readdir(dir))
            {
                const std::size_t length = std::strlen(entry->d_name);
                fonts += length > 4 && (std::strcmp(entry->d_name + length - 4, ".otf") == 0 || std::strcmp(entry->d_name + length - 4, ".ttf") == 0 ||
                                        std::strcmp(entry->d_name + length - 4, ".ttc") == 0);
            }
            ::closedir(dir);
        }
        folders += (folders.empty() ? "" : ", ") + folder + (fonts < 0 ? " (not listed)" : " (" + std::to_string(fonts) + " font files)");
    }
    std::string found;
    for (const Group &group : g_groups)
        found += std::string(found.empty() ? "" : " ") + group.script + "=" +
                 (group.found.empty() ? std::string("none") : group.found.substr(group.found.rfind('/') + 1) + (group.app ? "(app)" : ""));
    say("folders %s; %s; hebrew,arabic=DejaVuSans.ttf(app, joined and ordered by FriBidi); loaded when a text first needs them",
        folders.c_str(), found.c_str());
}

const std::vector<std::string> &loaded()
{
    return g_engine.loaded();
}

std::string visual(const std::string &text)
{
    return scripts_of(Rml::StringView(text)) & kRightToLeft ? Engine::visual_of(Rml::StringView(text)) : text;
}

} // namespace tube_rml_fonts

extern "C" void tube_rml_fonts_install(void)
{
    tube_rml_fonts::install("/app0/assets/fonts/");
}
