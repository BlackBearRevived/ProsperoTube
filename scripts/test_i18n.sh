#!/usr/bin/env bash
# Interface localization: the template and the generated tables are current,
# every catalog covers the template, the module passes its unit test under the
# sanitizers, and the provider marks interface rows only.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
python3 "${root}/scripts/i18n_extract.py" --check
python3 "${root}/scripts/i18n_build.py" --check
python3 - "${root}" <<'PY'
import json
import subprocess
import sys
root = sys.argv[1]
report = json.loads(subprocess.check_output([sys.executable, root + "/scripts/i18n_build.py", "--report", "--check"], text=True))
assert len(report) >= 21, "catalogs are missing"
# Every catalog covers the Afterglow interface and the provider's texts.
for row in report:
    print(f"{row['tag']:6} {row['name']:22} {row['coverage']:6.2f}%  missing {row['missing']}  (Afterglow: {row['missing_afterglow']} of {row['afterglow']})  stale {row['stale']}")
    held = row["coverage"]
    assert not row["missing_afterglow"] and not row["forms"], f"{row['tag']}: Afterglow texts or plural forms are missing"
    assert held >= 99.0 and not row["stale"], f"{row['tag']}: the catalog does not cover the template"
# The rule that finds the texts overlays put into EVO's documents; the page shown when Afterglow cannot
# draw (native/youtube.rml) stays English and out of the catalogs (1.000.010).
sys.path.insert(0, root + "/scripts")
from i18n_overlay import rml_texts
assert rml_texts("<p>  Two\n   lines </p><b>{{ row.title }}</b><i>ProsperoTube</i>") == ["Two lines"]
extract = open(root + "/scripts/i18n_extract.py", encoding="utf-8").read()
assert '(ROOT / "native/youtube.rml")' not in extract
PY
work="$(python3 "${root}/scripts/prepare_native.py")"
evo="${work}/projects/evoplayer"
destination="${root}/build/tests/i18n"
mkdir -p "${destination}"
flags=(-std=c11 -D_DEFAULT_SOURCE -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer
       -I"${root}/native" -I"${evo}/include" -I"${evo}/addons/include")
cc "${flags[@]}" "${root}/tests/test_i18n.c" "${root}/native/tube_i18n.c" -pthread -o "${destination}/test_i18n"
ASAN_OPTIONS=detect_leaks=1 "${destination}/test_i18n"
# The same test with the player interface path forced on: no catalog uses it yet.
cc "${flags[@]}" -DTUBE_I18N_TEST_KIT "${root}/tests/test_i18n.c" "${root}/native/tube_i18n.c" -pthread -o "${destination}/test_i18n_kit"
ASAN_OPTIONS=detect_leaks=1 "${destination}/test_i18n_kit"
# What prepare_native.py hands to the PS5 build is the module and tables tested here.
for name in tube_i18n.h tube_i18n_data.h; do cmp "${root}/native/${name}" "${evo}/addons/include/${name}"; done
cmp "${root}/native/tube_i18n.c" "${evo}/addons/src/tube_i18n.c"
grep -q "addons/src/tube_i18n.c" "${evo}/Makefile"
# Toasts are drawn by the player interface: both of their lines are asked for with its flag, so
# they stay English until its fonts hold the letters of a language.
[[ "$(grep -c 'tube_i18n_field(prospero_toast_.*TUBE_I18N_KIT);' "${evo}/src/evo_toast.c")" == 2 ]]
objects=()
for source in "${root}/native/tube_provider.c" "${root}/native/tube_remote.c" "${root}/native/tube_player_extra.c" "${root}/native/tube_backup.c" \
              "${root}/native/tube_phone.c" "${root}/native/tube_i18n.c" "${evo}/addons/src/cJSON.c" "${evo}/addons/src/evo_provider_mgr.c" "${evo}/src/evo_data_path.c"; do
  object="${destination}/$(basename "${source}" .c).o"
  cc "${flags[@]}" -c "${source}" -o "${object}"
  objects+=("${object}")
done
cc "${flags[@]}" -I"${root}/tests" "${root}/tests/test_i18n_provider.c" "${objects[@]}" -lm -pthread -o "${destination}/test_i18n_provider"
ASAN_OPTIONS=detect_leaks=1 "${destination}/test_i18n_provider"
