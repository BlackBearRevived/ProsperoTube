"""Interface localization: the few places where texts reach the screen ask native/tube_i18n.c.

The module and its tables, toasts, the mark on provider rows made of interface
texts (the Afterglow frame translates those), and the kit's text hook for the
player interface. See docs/LOCALIZATION.md.
"""
from pathlib import Path
import re
import shutil
import subprocess

NAMES = {"ProsperoTube", "YouTube", "SponsorBlock", "DeArrow"}
_TEXT = re.compile(r">([^<>]+)<")


def _runs(rml):
    for match in _TEXT.finditer(rml):
        raw = match.group(1)
        text = " ".join(raw.split())
        if "{{" in raw or not re.search(r"[A-Za-z]{3,}", text) or text in NAMES:
            continue
        if re.search(r'[;={}\[\]\\"]|&&|\|\|', text):      # program text between two comparisons, not a text node
            continue
        yield match, raw, text


def rml_texts(rml):
    """The static texts of a document an overlay patches (scripts/i18n_extract.py), in order, each once."""
    seen = []
    for _, _, text in _runs(rml):
        if text not in seen:
            seen.append(text)
    return seen


TOAST = '''    snprintf(prospero_toast_title,   sizeof(prospero_toast_title),   "%s", title);
    snprintf(prospero_toast_message, sizeof(prospero_toast_message), "%s", msg);
'''
KIT = '''    return list.text(*font.font, font.texture, value, x, baseline, size, color, align, tracking);'''


def apply_i18n_overlay(replace, player, work, root):
    work, root = Path(work), Path(root)
    # The module and its generated tables.
    for name in ("tube_i18n.c", "tube_i18n.h", "tube_i18n_data.h"):
        shutil.copyfile(root / "native" / name, work / player / ("addons/src" if name.endswith(".c") else "addons/include") / name)
    replace(player + "Makefile", "    addons/src/tube_provider.c", "    addons/src/tube_provider.c \\\n    addons/src/tube_i18n.c")
    # Toasts: every caller passes through toast(); its English classification stays ahead of the translation.
    # They are drawn by the player interface, whose fonts hold no accented letter: translated only in a
    # language those fonts cover (none today), so a toast is English rather than full of question marks.
    toast = player + "src/evo_toast.c"
    pin = (work / ".prosperotube-source").read_text().strip()
    source = subprocess.check_output(["git", "-C", str(root / "third_party/evo"), "show", f"{pin}:{toast}"])
    (work / toast).write_bytes(source)
    replace(toast, '#include "evo_toast.h"', '#include "evo_toast.h"\n#include "tube_i18n.h"')
    replace(toast, TOAST, TOAST + '''    if (tube_i18n_field) {
        tube_i18n_field(prospero_toast_title, sizeof(prospero_toast_title), TUBE_I18N_KIT);
        tube_i18n_field(prospero_toast_message, sizeof(prospero_toast_message), TUBE_I18N_LABELS | TUBE_I18N_KIT);
    }
''')
    # Provider rows made of interface texts carry a mark; rows of YouTube content never do.
    replace(player + "addons/include/evo_provider.h", "    char    now_title[128];",
            "    int     tube_interface;     /* ProsperoTube: built from interface texts, the browser may translate it */\n    char    now_title[128];")
    # The player interface: every line the kit draws passes through ui::text().
    fonts = "third_party/ps5-homebrew-ui/src/ui/fonts.hpp"
    if "tube_i18n_kit" in (work / fonts).read_text(encoding="utf-8"):
        return      # the kit sources are unpacked once and keep the hook
    replace(fonts, KIT, '''    char tube_i18n_text[256];
    if (tube_i18n_kit && value.size() < sizeof tube_i18n_text) {
        const std::string tube_i18n_source(value);
        if (tube_i18n_kit(tube_i18n_source.c_str(), tube_i18n_text, sizeof tube_i18n_text)) {
            // A layout made for the English line keeps its width: a longer translation is drawn smaller.
            const float wanted = font.font->measure(value, size, tracking), actual = font.font->measure(tube_i18n_text, size, tracking);
            const float scale = actual > wanted && actual > 0.0f ? wanted / actual : 1.0f;
            if (scale >= 0.72f)
                return list.text(*font.font, font.texture, tube_i18n_text, x, baseline, size * scale, color, align, tracking * scale);
        }
    }
''' + KIT)
    replace(fonts, "namespace hui::ui\n{", '''extern "C" int tube_i18n_kit(const char *source, char *out, std::size_t capacity) __attribute__((weak));

namespace hui::ui
{''')
