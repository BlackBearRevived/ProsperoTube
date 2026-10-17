// ProsperoTube - every script in the classic browser (#4).
// Copyright (C) 2026 BlackBearReloaded
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The classic interface is EVO's RmlUi browser, whose faces (Lato, Roboto,
// Noto Sans, DejaVu Sans) cover Latin, Greek, Cyrillic, Hebrew and Arabic
// letters but no Japanese, Chinese, Korean, Thai or Devanagari: RmlUi drew
// those as replacement boxes. And RmlUi's own font engine neither joins Arabic
// letters nor orders right-to-left text.
//
// tube_rml_fonts_install() puts a thin layer in front of RmlUi's font engine,
// right after EVO loaded its faces. Every text RmlUi measures or draws passes
// through it:
//   - the first text with letters of a script no loaded face has loads the
//     console's own font for it as a fallback face (the files under
//     /preinst/common/font that the text engine and the family's other apps
//     read: SST Japanese, DynaFont Hei, Yoon Gothic, SST Thai), or the face the
//     app carries (Noto Sans Devanagari). Only then, and only that one, so a
//     session that never shows Korean never reads the Korean font;
//   - text with right-to-left letters is given to GNU FriBidi (already linked
//     for the text engine): Arabic letters take their joined forms (DejaVu Sans
//     has them) and every line is put in visual order.
// Devanagari still has no reordering of its vowel signs here: the browser has
// no shaper. Afterglow shapes every script properly.
//
// One log line at install says which console font files were found for which
// script and whether the folder could be listed; one more line each time a face
// is loaded. Font file names only.

#pragma once

#include <string>
#include <vector>

extern "C" void tube_rml_fonts_install(void);

namespace tube_rml_fonts
{

// As tube_rml_fonts_install(), with the folder that holds the faces the app carries (the console:
// "/app0/assets/fonts/", served from the app's bundle).
void install(const std::string &app_fonts);
// The font files loaded as fallbacks so far, in order (for the tests).
const std::vector<std::string> &loaded();
// A text as the browser draws it: right-to-left runs in visual order, Arabic in joined forms.
// The text itself when it has no right-to-left letter.
std::string visual(const std::string &text);

} // namespace tube_rml_fonts
