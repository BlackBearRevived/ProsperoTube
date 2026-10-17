// ProsperoTube - the text engine behind EVO's kit screens in the classic interface (#4).
// Copyright (C) 2026 BlackBearReloaded
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The player's controls, its lists, dialogs and toasts are EVO's kit screens in
// both interfaces. With Afterglow on, its mounts run the text engine for them;
// in the classic interface nothing did, and the kit's baked faces (Latin,
// Greek, Cyrillic) drew every other letter of a title as '?'. EVO's kit
// application calls these around each part it draws (scripts/text_overlay.py).
// Implemented in mount.cpp, beside the app's platform.

#pragma once

#include "hui_agc_batch.hpp"
#include "ui/fonts.hpp"

namespace afterglow
{

// Before a part lays its text out: the engine starts (once) and is installed behind the kit's
// fonts, and its frame begins at the first part of a presented frame. Nothing while Afterglow is on.
void kit_text_begin(evo::hui_agc::AgcBatch &batch, const hui::ui::Fonts &fonts, int height, unsigned frame);
// After the part's text and before its list is drawn: new glyphs reach their texture.
void kit_text_end();

} // namespace afterglow
