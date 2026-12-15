#!/bin/sh
set -eu

cd "$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
repo=BusinessDirt/esphome-vitodens

fail() {
    echo "$1" >&2
    exit 1
}

[ "$#" -eq 0 ] || fail "Usage: ./scripts/release.sh"
[ "$(git branch --show-current)" = main ] || fail "Run this script on main."
status=$(git status --porcelain)
[ -z "$status" ] || fail "Commit all changes before releasing."

version=$(cat VERSION)
if ! LC_ALL=C awk 'NR != 1 || !/^v(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$/ {exit 1}' VERSION || [ -z "$version" ]; then
    fail "VERSION must contain a single version such as v5.0.0."
fi

command -v gh >/dev/null 2>&1 || fail "Install GitHub CLI and run gh auth login."
remote_head=$(gh api "repos/$repo/git/ref/heads/main" --jq '.object.sha')
[ "$remote_head" = "$(git rev-parse HEAD)" ] || fail "Sync main with $repo on GitHub before releasing."

# A failed lookup must not be interpreted as an absent tag.
tags=$(gh api "repos/$repo/git/matching-refs/tags/$version" --jq '.[].ref')
if printf '%s\n' "$tags" | grep -Fxq "refs/tags/$version"; then
    fail "Tag $version already exists on GitHub."
fi

gh workflow run ci.yml --repo "$repo" --ref main
echo "Requested $version. Follow the tests and release at https://github.com/$repo/actions/workflows/ci.yml"
