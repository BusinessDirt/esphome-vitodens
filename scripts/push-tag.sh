#!/bin/sh
set -eu

# VERSION and Git commands are resolved from the project root.
cd "$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"

remote=${1:-origin}
version=$(cat VERSION)

if ! printf '%s\n' "$version" | LC_ALL=C grep -Eq '^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$'; then
    echo 'VERSION must contain a version such as 1.0.0.' >&2
    exit 1
fi

status=$(git status --porcelain)
if [ -n "$status" ]; then
    echo 'Commit all changes, including VERSION, before releasing.' >&2
    exit 1
fi

tag="v$version"

git remote get-url "$remote" >/dev/null

if git show-ref --verify --quiet "refs/tags/$tag"; then
    echo "Tag $tag already exists locally." >&2
    exit 1
fi

# A failed remote lookup must never be treated as an absent tag.
remote_tag=$(git ls-remote --tags "$remote" "refs/tags/$tag")
if [ -n "$remote_tag" ]; then
    echo "Tag $tag already exists remotely." >&2
    exit 1
fi

git tag -a "$tag" -m "Release $tag"
git push "$remote" "refs/tags/$tag:refs/tags/$tag"

echo "Pushed $tag. GitHub Actions will create the release."
