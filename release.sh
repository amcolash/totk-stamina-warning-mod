#!/usr/bin/env bash
set -euo pipefail

MOD="$(cd "$(dirname "$0")" && pwd)"
ROOT="${TOTK_ROOT:-$(cd "$MOD/.." && pwd)}"
MOD_NAME="StaminaWarning"
MODS_DIR="${MODS_DIR:-$ROOT/game/mods}"
BUILD="$MOD/build"

cd "$MOD"

if [[ -n "$(git status --porcelain)" ]]; then
  echo "Error: working tree has uncommitted changes. Commit or stash them first." >&2
  exit 1
fi

# Determine version: explicit arg, or auto-bump minor from latest tag (default v1.0)
if [[ $# -ge 1 ]]; then
  VERSION="$1"
else
  git fetch --tags --quiet
  LATEST_TAG="$(git tag --sort=-v:refname | head -n1 || true)"
  if [[ -z "$LATEST_TAG" ]]; then
    VERSION="v1.0"
  elif [[ "$LATEST_TAG" =~ ^v?([0-9]+)\.([0-9]+)(\.[0-9]+)?$ ]]; then
    MAJOR="${BASH_REMATCH[1]}"
    MINOR="${BASH_REMATCH[2]}"
    VERSION="v${MAJOR}.$((MINOR + 1))"
  else
    echo "Error: latest tag '$LATEST_TAG' does not match vX.Y; pass version explicitly." >&2
    exit 1
  fi
fi

echo "Building $MOD_NAME ($VERSION)..."
"$MOD/build.sh"

if [[ ! -d "$MODS_DIR/$MOD_NAME" ]]; then
  echo "Error: mod folder not found at $MODS_DIR/$MOD_NAME" >&2
  exit 1
fi

mkdir -p "$BUILD"
ZIP_PATH="$BUILD/${MOD_NAME}-${VERSION}.zip"
rm -f "$ZIP_PATH"

echo "Packaging $ZIP_PATH..."
(cd "$MODS_DIR" && zip -r "$ZIP_PATH" "$MOD_NAME")

echo "Tagging and pushing $VERSION..."
git tag -a "$VERSION" -m "Release $VERSION"
git push origin HEAD "$VERSION"

echo "Creating GitHub release $VERSION..."
gh release create "$VERSION" "$ZIP_PATH" \
  --title "Stamina Warning Mod $VERSION" \
  --generate-notes

echo "Done: $VERSION ($ZIP_PATH)"
