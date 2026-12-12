#!/bin/sh
# Bump the semantic version in VERSION and regenerate the header.
# usage: scripts/version-bump.sh [major|minor|patch]
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
PART=${1:-patch}
VERSION=$(tr -d '[:space:]' < "$ROOT/VERSION")
OLD_IFS=$IFS; IFS=.; set -- $VERSION; IFS=$OLD_IFS
MAJOR=${1:-0}; MINOR=${2:-0}; PATCH=${3:-0}
case "$PART" in
  major) MAJOR=$((MAJOR + 1)); MINOR=0; PATCH=0 ;;
  minor) MINOR=$((MINOR + 1)); PATCH=0 ;;
  patch) PATCH=$((PATCH + 1)) ;;
  *) echo "usage: $0 [major|minor|patch]" >&2; exit 2 ;;
esac
printf '%s.%s.%s\n' "$MAJOR" "$MINOR" "$PATCH" > "$ROOT/VERSION"
"$ROOT/scripts/gen-version.sh"
printf '%s.%s.%s\n' "$MAJOR" "$MINOR" "$PATCH"
