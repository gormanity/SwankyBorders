#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(awk -F'"' '/^#define SWANKY_VERSION / {print $2}' src/version.h)
if [[ ! "$version" =~ ^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$ ]] ||
   [[ "${GITHUB_REF_TYPE:-}" == tag && "${GITHUB_REF_NAME:-}" != "v$version" ]]; then
  echo "Expected a stable VERSION and matching vX.Y.Z release tag" >&2
  exit 1
fi

mkdir -p bin
stage=$(mktemp -d "$PWD/bin/package.XXXXXX")
trap 'rm -rf "$stage"' EXIT
export MACOSX_DEPLOYMENT_TARGET=14.0 COPYFILE_DISABLE=1
for arch in arm64 x86_64; do
  target=$arch
  if [[ "$arch" == arm64 ]]; then target=aarch64; fi
  name="swankyborders-$version-$target-apple-darwin"
  payload="$stage/$name"
  mkdir "$payload"
  make release-binary ARCH="$arch" OUTPUT="$payload/borders"
  codesign --force --sign - "$payload/borders"
  cp docs/borders.1 LICENSE README.md "$payload/"
  tar -czf "$stage/$name.tar.gz" -C "$stage" "$name"
  mkdir "$stage/$arch"
  tar -xzf "$stage/$name.tar.gz" -C "$stage/$arch"
  exe="$stage/$arch/$name/borders"
  test "$(lipo -archs "$exe")" = "$arch"
  codesign --verify --strict "$exe"
  xcrun vtool -show-build "$exe" | grep -E 'minos 14[.]0$' >/dev/null
  if [[ "$(uname -m)" == "$arch" ]]; then
    "$exe" --version | grep -F "SwankyBorders v$version (based on JankyBorders"
  fi
done
(cd "$stage" && shasum -a 256 ./*.tar.gz > SHA256SUMS && shasum -a 256 -c SHA256SUMS)
mkdir -p bin/dist
mv "$stage/"*.tar.gz "$stage/SHA256SUMS" bin/dist/
