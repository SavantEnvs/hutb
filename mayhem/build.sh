#!/usr/bin/env bash
#
# mayhem/build.sh — build hutb's fuzz harnesses and unit-test runner.
#
# hutb is a CARLA fork; only LibCarla builds without Unreal Engine, and upstream's own LibCarla build
# (Util/BuildTools/Setup.sh) downloads and builds ~10 third-party libraries. The Dockerfile caches the
# ones the fuzzed code needs (rpclib, Recast/Detour under /opt/toolchains/deps; Boost, libpng from apt),
# and mayhem/Makefile compiles the LibCarla sources directly:
#   - build/fuzz: with $SANITIZER_FLAGS $DEBUG_FLAGS -> the harnesses (+ -standalone reproducers)
#       libcarla_fuzz.a   OpenDRIVE parsers, road map/mesh, geom, msgpack RPC types, sensor s11n
#       libcarla_client.a the client library + Detour around carla::nav::Navigation (fuzz_navigation only)
#   - build/test: with normal flags                -> upstream's client gtest suite + our known-answer test
# Re-runnable and offline: make only rebuilds what changed; deps come from apt and /opt/toolchains/deps.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC/mayhem"

# UBSan relaxation (one check, everywhere): rpclib's header-only msgpack unpacker does
# memcpy(dst, NULL, 0) for every empty str/bin (rpc/msgpack/v2/create_object_visitor.hpp:117), which
# UBSan's nonnull-attribute check flags. That unpacker is inlined into every LibCarla object and harness
# that includes carla/MsgPack.h (rpc types, sensor s11n, the client), so only nonnull-attribute is
# turned off, for all of them; ASan and the rest of UBSan stay on and halting. Empty when sanitizers are.
RELAX=""; [ -n "$SANITIZER_FLAGS" ] && RELAX="-fno-sanitize=nonnull-attribute"
FUZZ_FLAGS="-O1 -fsanitize=fuzzer-no-link $SANITIZER_FLAGS $RELAX $DEBUG_FLAGS"

# 1) LibCarla (the fuzzed project code), sanitized + DWARF 3.
# -fsanitize=fuzzer-no-link: SanCov edges in the library code so libFuzzer/Mayhem see its coverage.
make -j"$MAYHEM_JOBS" VARIANT=fuzz CXX="$CXX" CXXFLAGS_EXTRA="$FUZZ_FLAGS" all client

# 2) Harnesses: libFuzzer binary + standalone reproducer each.
INC=(-std=c++17 -w -I"$SRC/LibCarla/source" -Ibuild/fuzz/gen -I"$SRC/LibCarla/source/third-party"
     -isystem /opt/toolchains/deps/rpclib/include -isystem /opt/toolchains/deps/recast/include
     -DBOOST_ERROR_CODE_HEADER_ONLY)
OBJ=build/fuzz/h; mkdir -p "$OBJ"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c lsan_off.cc -o "$OBJ/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OBJ/standalone_main.o"
# fuzz_navigation also links the client library (Navigation's WalkerManager drives client::World),
# rpclib, Boost.Filesystem (carla/FileSystem.cpp) and libpng, as upstream's carla_client does.
declare -A LIBS=(
  [fuzz_navigation]="-Wl,--start-group build/fuzz/libcarla_client.a build/fuzz/libcarla_fuzz.a -Wl,--end-group
                     /opt/toolchains/deps/rpclib/lib/librpc.a -lboost_filesystem -lpng -lz")
for h in fuzz_opendrive fuzz_opendrive_mesh fuzz_msgpack_rpc fuzz_sensor_deserializer fuzz_navigation; do
  $CXX $FUZZ_FLAGS "${INC[@]}" -c "harnesses/$h.cpp" -o "$OBJ/$h.o"
  L=${LIBS[$h]:-build/fuzz/libcarla_fuzz.a}
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OBJ/$h.o" "$OBJ/lsan_off.o" $L -lpthread -o "$SRC/$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OBJ/standalone_main.o" "$OBJ/$h.o" "$OBJ/lsan_off.o" $L -lpthread \
      -o "$SRC/$h-standalone"
done

# 3) Test runner (normal flags): upstream's whole client gtest binary (test/common + test/client, as
#    LibCarla/cmake/test builds it), plus mayhem/tests/test_opendrive_known.cpp (known-answer
#    OpenDRIVE map queries). Linked against the client library built with the same normal flags.
make -j"$MAYHEM_JOBS" VARIANT=test CXX="$CXX" CXXFLAGS_EXTRA="-O2 $COVERAGE_FLAGS" tests
