#!/usr/bin/env bash
# mayhem/build.sh — builds the TTKMusicPlayer fuzz harnesses (sanitized, libFuzzer + standalone)
# and the known-answer selftest (normal flags) used by mayhem/test.sh. Uses only apt Qt6/taglib/zlib
# from the image: runs offline and is re-runnable. Build trees live in mayhem/build-*, binaries in
# mayhem/bin (all gitignored).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export CC CXX
cd "$SRC"
M="$SRC/mayhem"

# 1) sanitized + SanCov-instrumented project code and harnesses
# Qt6::Core adds QT_NO_DEBUG to every non-Debug config, which compiles out the project's Q_ASSERTs.
# CMake puts definitions before flags, so -UQT_NO_DEBUG here keeps them live in the fuzzed code.
FLAGS="$SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS -O1 -UQT_NO_DEBUG"
cmake -S "$M" -B "$M/build-fuzz" -DTTK_FUZZ=ON -DCMAKE_BUILD_TYPE=None \
  -DCMAKE_C_FLAGS="$FLAGS" -DCMAKE_CXX_FLAGS="$FLAGS" \
  -DFUZZ_ENGINE="$LIB_FUZZING_ENGINE" -DFUZZ_LINK_EXTRA="$SANITIZER_FLAGS -fsanitize=fuzzer-no-link" \
  -DSTANDALONE_MAIN="$STANDALONE_FUZZ_MAIN" -DLSAN_OFF="$M/lsan_off.cc"
cmake --build "$M/build-fuzz" -j"$MAYHEM_JOBS"

mkdir -p "$M/bin"
for t in fuzz_playlist fuzz_lrc fuzz_cue fuzz_dlna_xml fuzz_http_parser fuzz_crypto fuzz_wy_query fuzz_config_xml fuzz_skin; do
  cp -f "$M/build-fuzz/$t" "$M/build-fuzz/$t-standalone" "$M/bin/"
done

# 2) selftest oracle with the project's normal flags
cmake -S "$M" -B "$M/build-test" -DTTK_FUZZ=OFF -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build "$M/build-test" -j"$MAYHEM_JOBS"
cp -f "$M/build-test/ttk_selftest" "$M/bin/"
