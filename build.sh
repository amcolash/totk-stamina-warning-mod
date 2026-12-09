#!/usr/bin/env bash
set -euo pipefail

MOD="$(cd "$(dirname "$0")" && pwd)"
ROOT="${TOTK_ROOT:-$(cd "$MOD/.." && pwd)}"
BUILD="$MOD/build"
CLANG="${CLANG:-$ROOT/llvm/bin/clang++}"
LLD="${LLD:-$ROOT/llvm/bin/ld.lld}"
PY="${PY:-$ROOT/python/bin/python3}"
OUT_NSO="${OUT_NSO:-$ROOT/game/mods/StaminaWarning/exefs/subsdk9}"

mkdir -p "$BUILD"

ASM_FLAGS=(
  --target=aarch64-none-elf
  -march=armv8-a
  -fPIC
)

CXX_FLAGS=(
  --target=aarch64-none-elf
  -march=armv8-a
  -fPIC
  -ffreestanding
  -fno-builtin
  -fno-exceptions
  -fno-rtti
  -fno-stack-protector
  -fno-threadsafe-statics
  -O2
  -std=c++20
  -Wall -Wextra
)

"$CLANG" "${ASM_FLAGS[@]}" -c "$MOD/crt0.s" -o "$BUILD/crt0.o"
"$CLANG" "${ASM_FLAGS[@]}" -c "$MOD/inline_asm.s" -o "$BUILD/inline_asm.o"
"$CLANG" "${CXX_FLAGS[@]}" -c "$MOD/main.cpp" -o "$BUILD/main.o"

"$LLD" \
  -shared \
  -Bsymbolic \
  --gc-sections \
  -init stamina_warning_init \
  -T "$MOD/link.ld" \
  -o "$BUILD/stamina_warning.elf" \
  "$BUILD/crt0.o" "$BUILD/inline_asm.o" "$BUILD/main.o"

"$PY" "$MOD/elf2nso.py" "$BUILD/stamina_warning.elf" "$OUT_NSO"
