#!/usr/bin/env bash
# Take the docs' app screenshots (tests/shots/Scenes.cpp) from the real window on emulated rigs: builds
# wheelbri_doc_shots and runs every scene, or the ones named, into build/shots/<name>.png (Windows only). The window
# opens on screen while it runs: leave it alone. Compare with docs/images/, then --to-docs copies them there.
#
#   scripts/make/shots.sh                          every scene, into build/shots/
#   scripts/make/shots.sh --scene live-shadow-g25  one scene (repeat --scene for more)
#   scripts/make/shots.sh --list                   the scene names
#   scripts/make/shots.sh --out <folder>           elsewhere
#   scripts/make/shots.sh --to-docs                copy build/shots/*.png over docs/images/ (no build, no run)

# shellcheck source=common.sh
source "$(dirname "$0")/common.sh"

on_windows || fail "the screenshots are Windows' (the real Win32 window): run this in MSYS2 UCRT64"

out="$build_dir/shots"
scenes=()
list=0
to_docs=0
while [ $# -gt 0 ]; do
    case "$1" in
        --scene) [ $# -ge 2 ] || fail "--scene needs a name"; scenes+=("$2"); shift 2 ;;
        --out) [ $# -ge 2 ] || fail "--out needs a folder"; out=$2; shift 2 ;;
        --list) list=1; shift ;;
        --to-docs) to_docs=1; shift ;;
        *) fail "unknown option $1 (see the header of $0)" ;;
    esac
done

if [ "$to_docs" -eq 1 ]; then
    compgen -G "$out/*.png" >/dev/null || fail "no PNGs in $out: run shots.sh first"
    cp "$out"/*.png docs/images/
    ok "copied $(find "$out" -maxdepth 1 -name '*.png' | wc -l) PNGs into docs/images/"
    exit 0
fi

cmake_build wheelbri_doc_shots
runner="$build_dir/tests/wheelbri_doc_shots.exe"

if [ "$list" -eq 1 ]; then
    "$runner" --gtest_list_tests | awk '/^  Take\// { sub(/^  Take\//, ""); sub(/ .*/, ""); gsub(/_/, "-"); print }'
    exit 0
fi

filter='Docs/ShotRun.Take/*'
if [ ${#scenes[@]} -gt 0 ]; then
    filter=
    for scene in "${scenes[@]}"; do filter+="${filter:+:}Docs/ShotRun.Take/${scene//-/_}"; done
fi

mkdir -p "$out"
say "taking $([ ${#scenes[@]} -gt 0 ] && echo "${scenes[*]}" || echo "every scene") into $out..."
if ! WHEELBRI_SHOTS_OUT=$out "$runner" --gtest_filter="$filter" --gtest_brief=1 >"$out/run.log" 2>&1; then
    grep -E 'Failure|timed out at|^\[  FAILED' "$out/run.log" | head -40 || true
    fail "some scenes failed: $out/run.log"
fi
ok "$(find "$out" -maxdepth 1 -name '*.png' | wc -l) PNGs in $out"
