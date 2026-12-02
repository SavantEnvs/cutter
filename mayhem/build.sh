#!/usr/bin/env bash
# mayhem/build.sh — Cutter. Runs as `mayhem` in /mayhem; re-runnable and offline (rizin's meson
# subprojects are pre-fetched by the Dockerfile).
#  1) build-fuzz/: upstream Cutter (cutter_app + bundled rizin) through the wrapper project
#     mayhem/fuzz/CMakeLists.txt, Cutter compiled with $SANITIZER_FLAGS + SanCov + DWARF 3, then the
#     harnesses (libFuzzer + -standalone), each linking mayhem/lsan_off.cc (LSan off, ASan+UBSan on). Bundled rizin stays uninstrumented (a dependency; meson
#     reads no sanitizer flags), shared, installed in build-fuzz/cutter/Rizin-prefix and found by rpath.
#  2) build-test/: upstream's QtTest unit layer with NORMAL flags, linked against the same rizin.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export CC CXX
# meson (bundled rizin) must not inherit compile flags from the environment.
unset CFLAGS CXXFLAGS LDFLAGS
cd "$SRC"

COMMON_OPTS=(
    -G Ninja
    -DCMAKE_BUILD_TYPE=RelWithDebInfo
    -DCUTTER_QT=6
    -DCUTTER_ENABLE_TRANSLATIONS=OFF
    -DCUTTER_ENABLE_PYTHON=OFF
    -DCUTTER_ENABLE_KSYNTAXHIGHLIGHTING=OFF
    -DCUTTER_ENABLE_GRAPHVIZ=OFF
    -DCUTTER_ENABLE_SIGDB=OFF
    -DCUTTER_INCLUDE_GIT_HASH=OFF
)

# 1) fuzz build
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$SRC/build-fuzz-standalone-main.o"
FUZZ_CXXFLAGS="$SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS"
cmake -S mayhem/fuzz -B build-fuzz "${COMMON_OPTS[@]}" \
    -DCUTTER_USE_BUNDLED_RIZIN=ON \
    -DCMAKE_C_FLAGS="$FUZZ_CXXFLAGS" \
    -DCMAKE_CXX_FLAGS="$FUZZ_CXXFLAGS" \
    -DCMAKE_CXX_FLAGS_RELWITHDEBINFO="-O1" \
    -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O1" \
    -DCMAKE_EXE_LINKER_FLAGS="$SANITIZER_FLAGS" \
    -DFUZZ_ENGINE="$LIB_FUZZING_ENGINE" \
    -DLSAN_OFF_SRC="$SRC/mayhem/lsan_off.cc" \
    -DSTANDALONE_MAIN_OBJ="$SRC/build-fuzz-standalone-main.o"
cmake --build build-fuzz -j"$MAYHEM_JOBS" --target \
    fuzz_search fuzz_search-standalone fuzz_highlighter fuzz_highlighter-standalone \
    fuzz_loadfile fuzz_loadfile-standalone
for t in fuzz_search fuzz_highlighter fuzz_loadfile; do
    install -m 755 "build-fuzz/bin/$t" "/mayhem/$t"
    install -m 755 "build-fuzz/bin/$t-standalone" "/mayhem/$t-standalone"
done

# 2) unit-test build (normal flags), against the rizin installed by step 1
mkdir -p build-test/no-testbins
cmake -S . -B build-test "${COMMON_OPTS[@]}" \
    -DCUTTER_USE_BUNDLED_RIZIN=OFF \
    -DCMAKE_PREFIX_PATH="$SRC/build-fuzz/cutter/Rizin-prefix" \
    -DCUTTER_ENABLE_TEST=ON \
    -DCUTTER_TESTBINS_DIR="$SRC/build-test/no-testbins" \
    -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
    -DCMAKE_EXE_LINKER_FLAGS="$COVERAGE_FLAGS -Wl,-rpath,$SRC/build-fuzz/cutter/Rizin-prefix/lib"
cmake --build build-test -j"$MAYHEM_JOBS" --target tests_unit
