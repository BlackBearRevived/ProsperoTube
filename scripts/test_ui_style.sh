#!/usr/bin/env bash
# Interface preferences without a screen (tests/test_ui_style.c): value lists, validation, the video
# actions menu and the Circle rules, under sanitizers. SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
destination="${root}/build/tests/ui-style"
mkdir -p "${destination}"
cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I"${root}/native" "${root}/tests/test_ui_style.c" -lm -o "${destination}/style"
ASAN_OPTIONS=detect_leaks=1 "${destination}/style"
