#!/usr/bin/env bash
#
# mayhem/test.sh — RUN the LibCarla unit tests mayhem/build.sh built (normal flags):
# upstream's whole client gtest binary, as Util/BuildTools/Check.sh runs it (every test in
# LibCarla/source/test/common and test/client, incl. test_opendrive over the opendrive-test-files
# 0.1.4 maps; test_streaming/test_rpc use loopback sockets only), plus
# mayhem/tests/test_opendrive_known.cpp (known-answer OpenDRIVE load + map queries). Nothing is left
# out of the client binary. Upstream's separate server binary (test/server: ROS2/FastDDS CDR type
# hashes, ROS2 middleware, a streaming throughput benchmark) needs the server-config LibCarla with
# FastDDS, which none of the fuzzed client code uses, so it is not built.
# Emits a CTRF summary; exit non-zero iff a test failed.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

RUNNER="$SRC/mayhem/build/test/carla_tests"
if [ ! -x "$RUNNER" ]; then
  echo "test runner $RUNNER missing — run mayhem/build.sh first" >&2
  emit_ctrf gtest 0 1
  exit 1
fi

xml="$(mktemp "${TMPDIR:-/tmp}/carla-tests.XXXXXX.xml")"
"$RUNNER" --gtest_output="xml:$xml"
rc=$?
attr() { grep -m1 -o "<testsuites [^>]*" "$xml" 2>/dev/null | grep -o " $1=\"[0-9]*\"" | grep -o "[0-9]*"; }
total=$(attr tests); failures=$(attr failures); errors=$(attr errors); skipped=$(attr disabled)
rm -f "$xml"
# No XML (runner neutered / crashed) means nothing was verified: count it as a failure.
if [ -z "$total" ] || [ "$total" -eq 0 ]; then
  echo "gtest produced no results (rc=$rc)" >&2
  emit_ctrf gtest 0 1
  exit 1
fi
failed=$(( ${failures:-0} + ${errors:-0} ))
[ "$rc" -ne 0 ] && [ "$failed" -eq 0 ] && failed=1
passed=$(( total - failed ))
emit_ctrf gtest "$passed" "$failed" "${skipped:-0}"
