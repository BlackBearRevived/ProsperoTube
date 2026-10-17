#!/usr/bin/env bash
# Every script in the classic interface (#4): tests/test_classic_fonts.cpp on the pinned host
# RmlUi with EVO's faces, native/afterglow/app/rml_fonts.cpp in front of its font engine and a
# folder laid out like the console's font folder (this PC's fonts under the console's names);
# then the overlays that hook it and the kit screens' text engine into EVO apply.
# A machine without those stand-ins skips the drawing (TUBE_TEXT_REQUIRE_FONTS=1: a failure).
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
work="$(python3 "${root}/scripts/prepare_native.py")"
evo="${work}/projects/evoplayer"
grep -q 'tube_rml_fonts_install();' "${evo}/ui_rml/src/evo_rmlui_app.cpp"
[[ "$(grep -c 'afterglow::kit_text_begin(batch, fonts, height, frame_serial);' "${evo}/ui_kit/src/evo_hui_app.cpp")" == 2 ]]
[[ "$(grep -c 'afterglow::kit_text_end();' "${evo}/ui_kit/src/evo_hui_app.cpp")" == 2 ]]
cmp "${root}/native/fonts/NotoSansDevanagari-Regular.ttf" "${evo}/assets/fonts/NotoSansDevanagari-Regular.ttf"
[[ -f "${evo}/assets/prosperotube-notices/NotoSansDevanagari-OFL.txt" ]]
source "${root}/scripts/rmlui_host.sh"
deps="$(bash "${root}/scripts/text_deps.sh" plain)"
windows=${TUBE_TEXT_WINDOWS_FONTS:-/mnt/c/Windows/Fonts}
if ! [[ -f $windows/YuGothR.ttc && -f $windows/msyh.ttc && -f $windows/malgun.ttf && -f $windows/LeelawUI.ttf ]]; then
  echo "classic fonts: skipped for want of this PC's stand-ins for the console's fonts"
  [[ "${TUBE_TEXT_REQUIRE_FONTS:-}" != 1 ]]
  exit 0
fi
destination="${root}/build/tests/classic-fonts"
rm -rf "${destination}"
mkdir -p "${destination}/console"
ln -s "$windows/YuGothR.ttc" "${destination}/console/SSTJpPro-Regular.otf"
ln -s "$windows/msyh.ttc" "${destination}/console/DFHEI5-SONY.ttf"
ln -s "$windows/malgun.ttf" "${destination}/console/YoonGothicProSIE760.otf"
ln -s "$windows/LeelawUI.ttf" "${destination}/console/SSTThai-Medium.otf"
g++ -O1 -g -std=c++17 -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I"${root}/native/afterglow/.." -I"${root}/tests" -I"${evo}/ui_rml/include" -I"${evo}/include" -I"${rmlui_include}" \
  $(grep fribidi "${deps}/include.flags" | tr '\n' ' ') -DFRIBIDI_LIB_STATIC $(pkg-config --cflags freetype2) \
  "${root}/tests/test_classic_fonts.cpp" "${root}/native/afterglow/app/rml_fonts.cpp" \
  "${evo}/ui_rml/src/evo_rmlui_render.cpp" "${evo}/ui_rml/src/evo_rmlui_system.cpp" \
  "${rmlui_library}" "${deps}/libfribidi.a" $(pkg-config --libs freetype2) -pthread -o "${destination}/test"
export ASAN_OPTIONS=detect_leaks=0
TUBE_TEXT_FONTS="${destination}/console" "${destination}/test" "${evo}/assets/fonts" "${root}/native/fonts"
