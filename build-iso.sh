#!/bin/bash
# Builds the FeatherOS ISO into ./out using the builder container.
# --incremental reuses the last build (see build/incremental.sh).
# FEATHEROS_CACHE names the volume or directory kept between builds.
# FEATHEROS_WORK names the scratch volume: one per worktree, so a build never
# wipes another worktree's work.
#
# --packages builds only the packages this checkout changed from main
# (committed or not), never all of them by accident: a full package build
# takes every core for many minutes, and with several sessions at once it froze
# the PC. FEATHEROS_ONLY="a b" names them instead; FEATHEROS_ALL=1 builds everything
# (publishing with --full, and CI).
# Patched Debian rebuilds and the compiler cache are shared by every build on
# the PC (featheros-rebuilds, featheros-ccache), so a new worktree starts warm.
# FEATHEROS_REBUILDS names another volume or directory for the rebuilds (CI's).
# FEATHEROS_REBUILDS_FROM=https://deb.wildos.io first fills it with the rebuilds
# already published there (tools/fetch-rebuilds.sh), so they aren't compiled;
# --fetch-rebuilds does only that and reports what a build would compile.
# FEATHEROS_BUILD_MEMORY caps one build (10g by default): a build that needs more
# fails on its own instead of freezing every other build and VM.
#
# Builds on one PC take turns; FEATHEROS_BUILD_SLOTS lets that many run at once
# (one by default). FEATHEROS_PUBLISH=1 marks a publish, which has a slot of its
# own and so never waits behind a development build.
set -euo pipefail
cd "$(dirname "$0")"

# A worktree made from Windows records its git directory as a Windows path
# (gitdir: C:/...), which git under WSL cannot follow. Without git the patch
# counts below come out empty and the build misses the rebuild cache and
# compiles LibreOffice and the patched KDE libraries again for an hour.
if ! git rev-parse --git-dir >/dev/null 2>&1 && [ -f .git ] && command -v wslpath >/dev/null; then
    gitdir=$(sed -n 's/^gitdir: //p' .git | tr -d '\r')
    GIT_DIR=$(wslpath -u "$gitdir") GIT_WORK_TREE=$PWD
    export GIT_DIR GIT_WORK_TREE
fi
git rev-parse --git-dir >/dev/null 2>&1 || { echo "git cannot read this checkout, so the build would miss the rebuild cache." >&2; exit 1; }

if [ "${1:-}" = --packages ] && [ -z "${FEATHEROS_ONLY+set}" ] && [ "${FEATHEROS_ALL:-}" != 1 ]; then
    base=$(git merge-base HEAD origin/main 2>/dev/null || git merge-base HEAD main)
    # branding/ is copied into featheros-branding when it builds.
    FEATHEROS_ONLY=$({ git diff --name-only "$base" -- packages branding; git ls-files --others --exclude-standard -- packages branding; } |
        awk -F/ '$1 == "branding" { print "featheros-branding"; next } NF > 2 { print $2 }' | sort -u | tr '\n' ' ')
    FEATHEROS_ONLY=${FEATHEROS_ONLY% }
    export FEATHEROS_ONLY
    if [ -z "$FEATHEROS_ONLY" ]; then
        echo "No FeatherOS package differs from main here, so there is nothing to build."
        echo "Name packages with FEATHEROS_ONLY=\"featheros-mail ...\", or set FEATHEROS_ALL=1 for every package."
        exit 0
    fi
    echo "Building only what changed from main: $FEATHEROS_ONLY"
fi
if [ "${FEATHEROS_ALL:-}" = 1 ]; then unset FEATHEROS_ONLY; fi

# One cache for every build on this PC: the Debian packages FeatherOS patches
# (Calamares, KDE libraries) take many minutes to compile and are kept there by
# recipe, so a cache per worktree compiled them again for every agent. A path
# (CI's directory) is still honoured.
cache=${FEATHEROS_CACHE:-featheros-cache}
case "$cache" in
    /*|./*|[A-Za-z]:*) ;;
    *) [ "$cache" = featheros-cache ] || echo "Using the shared featheros-cache volume, not $cache"; cache=featheros-cache ;;
esac

docker build -t featheros-builder build
mkdir -p out

# How many commits changed each set of patches FeatherOS applies to a Debian
# package, for the +wildosN version of the rebuild (featheros_suffix in
# build/build.sh). Counted here because the builder has no git.
patch_counts=
for dir in build/patches/*/; do
    n=$(git rev-list --count HEAD -- "$dir") || { echo "Could not count the commits in $dir" >&2; exit 1; }
    patch_counts="$patch_counts $(basename "$dir")=$n"
done

# A volume name passes as it is; a directory is mounted by its full path.
rebuilds=${FEATHEROS_REBUILDS:-featheros-rebuilds}
case "$rebuilds" in
    /*|./*) mkdir -p "$rebuilds" && rebuilds=$(cd "$rebuilds" && pwd) ;;
esac
if [ "${1:-}" = --fetch-rebuilds ] || [ -n "${FEATHEROS_REBUILDS_FROM:-}" ]; then
    docker run --rm \
        -e FEATHEROS_PATCH_COUNTS="$patch_counts" \
        -e FEATHEROS_REBUILDS_FROM \
        -e FEATHEROS_REBUILDS_PRUNE \
        -e GITHUB_ACTIONS \
        -v "$PWD":/src:ro \
        -v "$rebuilds":/rebuilds \
        featheros-builder bash /src/tools/fetch-rebuilds.sh
    if [ "${1:-}" = --fetch-rebuilds ]; then exit 0; fi
fi

docker run --rm --privileged \
    --memory "${FEATHEROS_BUILD_MEMORY:-10g}" --memory-swap "${FEATHEROS_BUILD_MEMORY:-10g}" \
    -e FEATHEROS_REVISION="${FEATHEROS_REVISION:-}" \
    -e FEATHEROS_PATCH_COUNTS="$patch_counts" \
    -e FEATHEROS_ONLY \
    -e FEATHEROS_PUBLISH \
    -e FEATHEROS_PACKAGES_FROM \
    -e FEATHEROS_BUILD_SLOTS     -e FEATHEROS_UPDATES_KEY \
    -e FEATHEROS_CHECKOUT="$PWD" \
    -v "$PWD":/src:ro \
    -v "$PWD/out":/out \
    -v "${FEATHEROS_WORK:-featheros-work}":/work \
    -v "$cache":/cache \
    -v "$rebuilds":/rebuilds \
    -v featheros-ccache:/ccache \
    featheros-builder bash /src/build/build.sh "$@"
