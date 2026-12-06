#!/usr/bin/env bash
# Release the next version: bumps `VERSION` in CMakeLists.txt, turns CHANGELOG.md's "## Unreleased" into
# "## <version> (<date>)", commits the three files as "Version <version>", tags it "v<version>" (annotated, "WheelBri
# <version>") and pushes the branch and the tag (CI builds the packages from the tag). Write README.md's "## What's new
# in <version>" first: the script stops without it. Other uncommitted changes stop it too.
#
#   scripts/make/release.sh               next patch (1.0.5 -> 1.0.6)
#   scripts/make/release.sh --minor       1.0.5 -> 1.1.0
#   scripts/make/release.sh --major       1.0.5 -> 2.0.0
#   scripts/make/release.sh --dry-run     say what it would do, change nothing

# shellcheck source=common.sh
source "$(dirname "$0")/common.sh"

part="patch"
dry=0
for arg in "$@"; do
    case "$arg" in
        --minor) part=minor ;;
        --major) part=major ;;
        --dry-run) dry=1 ;;
        *) fail "unknown option: $arg (--minor, --major, --dry-run)" ;;
    esac
done

need git "MSYS2: pacman -S git"

current=$(awk '/^project\(wheelbri/ {p=1} p && $1 == "VERSION" {print $2; exit}' CMakeLists.txt)
[[ $current =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || fail "no VERSION x.y.z under project(wheelbri in CMakeLists.txt"
IFS=. read -r major minor patch <<<"$current"
case "$part" in
    major) next="$((major + 1)).0.0" ;;
    minor) next="$major.$((minor + 1)).0" ;;
    patch) next="$major.$minor.$((patch + 1))" ;;
esac
tag="v$next"

git rev-parse -q --verify "refs/tags/$tag" >/dev/null && fail "tag $tag exists already"
others=$(git status --porcelain | awk '{f=$NF} f != "README.md" && f != "CHANGELOG.md"')
[[ -z $others ]] || fail "commit or stash these first:"$'\n'"$others"
grep -q "^## What's new in $next\$" README.md || fail "README.md has no \"## What's new in $next\" yet"
if grep -q '^## Unreleased$' CHANGELOG.md; then
    changelog="rename \"## Unreleased\" to \"## $next ($(date +%F))\""
elif grep -q "^## $next (" CHANGELOG.md; then
    changelog="has \"## $next\" already"
else
    fail "CHANGELOG.md has neither \"## Unreleased\" nor \"## $next (\""
fi
branch=$(git symbolic-ref --short HEAD) || fail "not on a branch"

say "$current -> $next on $branch; CHANGELOG.md: $changelog; push $branch and $tag to origin"
[[ $dry == 1 ]] && { ok "dry run: nothing changed"; exit 0; }

sed -i "/^project(wheelbri/,/)/ s/^\(    VERSION \)$current\$/\1$next/" CMakeLists.txt
grep -q "^    VERSION $next\$" CMakeLists.txt || fail "CMakeLists.txt: VERSION not changed"
sed -i "s/^## Unreleased\$/## $next ($(date +%F))/" CHANGELOG.md

git add CMakeLists.txt CHANGELOG.md README.md
git commit -q -m "Version $next"
git tag -a "$tag" -m "WheelBri $next"
git push -q origin "$branch"
git push -q origin "$tag"
ok "released $tag"
