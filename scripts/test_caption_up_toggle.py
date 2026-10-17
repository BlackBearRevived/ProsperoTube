"""Run the generated Up toggle of the player (Classic and Afterglow share it): with no caption
track loaded, Up turns captions on with the preferred YouTube track, an automatic or a
translated one included; otherwise it toggles the loaded track as before."""
from pathlib import Path
import os, subprocess, tempfile
root = Path(__file__).resolve().parents[1]
work = Path(subprocess.check_output(["python3", str(root / "scripts/prepare_native.py")], text=True).strip())
screen = (work / "projects/evoplayer/core/src/screens/PlayerScreen.cpp").read_text()

def part(source, start, end):
    a = source.index(start); return source[a:source.index(end, a) + len(end)]

block = part(screen, "            // ProsperoTube Up captions (extracted by host tests).", "            // End ProsperoTube Up captions.")
up = part(screen, "    if (pressed & PadButtons::Up) {", "        return true;\n    }")
assert block in up and up.index(block) < up.index("prospero_subtitle_toggle();")
assert '#include "tube_i18n.h"' in screen

code = r'''
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
static int prospero_subtitle_enabled = 0, prospero_subtitle_count = 0, owned = 0, playing = 1, preferred = 2, accepted = 2, toggled = 0;
static std::vector<std::string> tracks = {"de", "en", "fr-en"}, begun, toasts;
static std::string asked;
static const char* tube_i18n_language() { return "fr"; }
static int tube_phone_owns_media() { return owned; }
static int tube_phone_video(const char* url, char video[12]) {
    if (!playing || std::strcmp(url, "http://127.0.0.1/media/video")) return 0;
    std::strcpy(video, "abcdefghijk"); return 1;
}
static int tube_caption_track_preferred(const char* language) { asked = language; return preferred; }
static const char* tube_caption_track_language(int i) { return i >= 0 && i < static_cast<int>(tracks.size()) ? tracks[i].c_str() : ""; }
static int tube_caption_switch_begin(const char* language, unsigned owner, int sequence) {
    assert(!owner && !sequence); begun.push_back(language); return accepted;
}
static void toast(const char* title, const char* text) { toasts.push_back(std::string(title) + ": " + text); }
static void prospero_subtitle_toggle() { prospero_subtitle_enabled = !prospero_subtitle_enabled; ++toggled; }
struct Playback { std::string getCurrentFilePath() const { return "http://127.0.0.1/media/video"; } };
static bool up(const Playback* playback) {
'''+block+r'''
    prospero_subtitle_toggle();
    return false;
}
int main() {
    Playback playback;
    // Nothing loaded: the preferred track (here the translation) is fetched as the picker would.
    assert(up(&playback) && begun == std::vector<std::string>{"fr-en"} && asked == "fr" && !toggled);
    assert(toasts.back() == "SUBTITLES: Loading...");
    // A loaded track, or captions already on: the plain toggle.
    prospero_subtitle_count = 3; assert(!up(&playback) && toggled == 1 && begun.size() == 1);
    prospero_subtitle_count = 0; prospero_subtitle_enabled = 1; assert(!up(&playback) && toggled == 2 && begun.size() == 1);
    // No YouTube track to choose, the phone in charge, another file, or a refused switch: the plain toggle.
    prospero_subtitle_enabled = 0; preferred = -1; assert(!up(&playback) && toggled == 3);
    prospero_subtitle_enabled = 0; preferred = 1; owned = 1; assert(!up(&playback) && toggled == 4);
    prospero_subtitle_enabled = 0; owned = 0; playing = 0; assert(!up(&playback) && toggled == 5);
    prospero_subtitle_enabled = 0; playing = 1; accepted = 0; assert(!up(&playback) && toggled == 6 && begun.back() == "en");
    std::puts("PASS: generated Up toggle: preferred YouTube track (automatic or translated too) when none is loaded, plain toggle otherwise");
}
'''
with tempfile.TemporaryDirectory(prefix="tube-caption-up-") as temp:
    temp = Path(temp); (temp / "test.cpp").write_text(code)
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined",
                    "-fno-omit-frame-pointer", str(temp / "test.cpp"), "-o", str(temp / "test")], check=True)
    subprocess.run([str(temp / "test")], check=True)
