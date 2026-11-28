#!/bin/bash
# upstream.sh [-p] [NAME...] - what changed in FRIK, ROCK, PAPER, CF, HIGGS, DRS and PLANCK since NGVR took from them.
#
# Each project is a plain clone in refs/NAME (refs/ is kept out of NGVR's git), made here if it's missing. For every row of
# docs/UPSTREAM.tsv it fetches, then lists the upstream commits since the recorded one that touch that row's path, with a diff stat;
# -p prints the whole diff too. Nothing is merged: an upstream change is read, then ported by hand into the NGVR file, and the row's
# commit moved on. NAME limits it to some projects (frik rock paper cf higgs drs planck dxvk).
cd "$(dirname "$0")/.." || exit 1
declare -A URL=(
    [frik]=https://github.com/rollingrock/Fallout-4-VR-Body
    [rock]=https://github.com/brunocatani/ROCK
    [paper]=https://github.com/brunocatani/PAPER
    [cf]=https://github.com/ArthurHub/F4VR-CommonFramework
    [higgs]=https://github.com/adamhynek/higgs
    [drs]=https://github.com/80x08/DynamicRagdollSystem-F4
    [planck]=https://github.com/adamhynek/activeragdoll
    [dxvk]=https://github.com/doitsujin/dxvk
    [virtualholsters]=https://github.com/CylonSurfer/VirtualHolsters
)
patch=0
[ "$1" = "-p" ] && { patch=1; shift; }
want=("$@")
[ ${#want[@]} -eq 0 ] && want=(frik rock paper cf higgs drs planck dxvk virtualholsters)

declare -A fetched
for name in "${want[@]}"; do
    [ -n "${URL[$name]}" ] || { echo "unknown project $name" >&2; exit 2; }
    if [ ! -d "refs/$name/.git" ]; then
        echo "== cloning $name into refs/$name"
        git clone -q "${URL[$name]}" "refs/$name" || exit 1
    fi
    # A shallow clone has no history to compare against: deepen it once.
    if [ "$(git -C "refs/$name" rev-parse --is-shallow-repository)" = true ]; then
        git -C "refs/$name" fetch -q --unshallow origin || { echo "$name: fetch failed" >&2; continue; }
    else
        git -C "refs/$name" fetch -q origin || { echo "$name: fetch failed" >&2; continue; }
    fi
    fetched[$name]=1
    head=$(git -C "refs/$name" rev-parse --short origin/HEAD 2>/dev/null || git -C "refs/$name" rev-parse --short '@{u}')
    echo "== $name: upstream at $head ($(git -C "refs/$name" log -1 --format=%cs "$head"))"
done

while IFS=$'\t' read -r file name path commit kind what; do
    case "$file" in ''|'#'*) continue ;; esac
    [ -n "${fetched[$name]}" ] || continue
    git -C "refs/$name" cat-file -e "$commit^{commit}" 2>/dev/null || { echo "-- $file <- $name: no commit '$commit' in refs/$name" >&2; continue; }
    head=$(git -C "refs/$name" rev-parse origin/HEAD 2>/dev/null || git -C "refs/$name" rev-parse '@{u}')
    count=$(git -C "refs/$name" rev-list --count "$commit..$head" -- "$path")
    if [ "$count" -eq 0 ]; then
        echo "-- $file <- $name $path: nothing new since $commit"
        continue
    fi
    echo "-- $file <- $name $path ($kind: $what): $count new commits since $commit"
    git -C "refs/$name" log --oneline "$commit..$head" -- "$path" | sed 's/^/     /'
    git -C "refs/$name" diff --stat "$commit" "$head" -- "$path" | sed 's/^/     /'
    [ $patch -eq 1 ] && git -C "refs/$name" --no-pager diff "$commit" "$head" -- "$path"
done < docs/UPSTREAM.tsv
