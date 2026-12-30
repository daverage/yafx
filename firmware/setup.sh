#!/bin/sh
# Installs the JieLi toolchain (clang 4.0.1 pi32v2 + ld), where build.sh looks for it (~/.jieli/toolchain).
# The download is pinned: the file's SHA-256 is checked, and nothing is installed if it differs.
# The toolchain is JieLi's, not ours: it is never committed, only downloaded from JieLi's own server (see docs/BUILDING.md).
# Next to it (~/.jieli/pi32v2-llvm) goes pi32v2-llvm, the open compiler (LLVM 23) that builds the engine, pinned the same way.
#   JIELI_DEST=/dir   install elsewhere (default ~/.jieli); the Dockerfile uses this
set -e
TC_URL="https://jl-update.oss-cn-shenzhen.aliyuncs.com/jieli-linux-toolchains-20260730.1.tar.xz"
TC_SHA256="a1545cddbc451a06bac43eb5cd96d831470c42a97c5c0b1f98879a20fc7647bd"
LL_NAME="pi32v2-llvm-23.1.8-6-linux-x64"
LL_URL="https://github.com/tidelands/pi32v2-llvm/releases/download/pi32v2-23.1.8-6/$LL_NAME.tar.xz"
LL_SHA256="18573c12d80b9c94d69b5a977e6a1f971d8c79729eec958a7bf882fe6d35a983"
echo "== Prerequisites (curl, xz, ca-certificates) =="
if ! command -v curl >/dev/null || ! command -v xz >/dev/null; then
  apt-get update -y >/dev/null 2>&1 || true
  apt-get install -y curl xz-utils ca-certificates >/dev/null 2>&1 || \
    { echo "WARNING: install them by hand: apt-get install curl xz-utils"; }
fi
DEST="${JIELI_DEST:-$HOME/.jieli}"; mkdir -p "$DEST"
TMP="$(mktemp)"; trap 'rm -f "$TMP"' EXIT
fetch() {   # URL SHA256 -> $TMP, checked
  curl -fL --retry 3 -o "$TMP" "$1"
  GOT="$(sha256sum "$TMP" 2>/dev/null | cut -d' ' -f1)"
  [ -n "$GOT" ] || GOT="$(shasum -a 256 "$TMP" | cut -d' ' -f1)"
  if [ "$GOT" != "$2" ]; then
    echo "FAILED: checksum mismatch: $1"; echo "  expected $2"; echo "  got      $GOT"
    echo "  The file may have been replaced: see docs/BUILDING.md before updating the pin."; exit 1
  fi
}
echo "== Downloading the JieLi toolchain (jl-update.oss-cn-shenzhen.aliyuncs.com, JieLi's download server) =="
fetch "$TC_URL" "$TC_SHA256"
tar -xJf "$TMP" -C "$DEST"
TC="$(ls -d "$DEST"/jieli-linux-toolchains-* 2>/dev/null | sort | tail -1)"
[ -n "$TC" ] || { echo "FAILED: nothing extracted."; exit 1; }
ln -sfn "$(basename "$TC")" "$DEST/toolchain"
echo "== Downloading pi32v2-llvm, the engine's compiler (github.com/tidelands/pi32v2-llvm) =="
fetch "$LL_URL" "$LL_SHA256"
tar -xJf "$TMP" -C "$DEST"
ln -sfn "$LL_NAME" "$DEST/pi32v2-llvm"
echo "== Check =="
echo "JIELI_TOOLCHAIN=$DEST/toolchain"
[ -x "$DEST/toolchain/pi32v2/bin/clang" ] && echo "  clang   : OK" || echo "  clang   : MISSING (failed)"
[ -x "$DEST/toolchain/pi32v2/bin/ld" ]    && echo "  ld      : OK" || echo "  ld      : MISSING"
[ -x "$DEST/toolchain/common/bin/objcopy" ] && echo "  objcopy : OK" || echo "  objcopy : MISSING"
[ -x "$DEST/pi32v2-llvm/bin/clang" ]      && echo "  llvm    : OK" || echo "  llvm    : MISSING"
echo "Done. You can run make build (or node tools/op.mjs build)."
