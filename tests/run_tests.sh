#!/usr/bin/env bash
# ==========================================================================
# tests/run_tests.sh — runs the kernel isolation tests headless and checks
# the output. See tests/README.md.
#
#   tests/run_tests.sh              run every tests/*.test
#   tests/run_tests.sh shm_share    run one test
#
# Spec directives (tests/<name>.test): programs, seconds, input (keys typed,
# with \\r \\n \\b escapes), and the checks must, mustnot, once, after.
#
# For each test: clean build with TEST=<name> (selects that test's processes
# in os/kernel/src/test_harness.c), write its programs to build/disk.img at
# the LBAs in the .test file, run the simulator for the given seconds, then
# check the output (the GPU stream, which carries the console text).
# ==========================================================================
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 1

SIM=build/sim/obj/Vtb
GPU=/tmp/bb6502_gpu       # the simulator writes its console here (tb.v)
IN=/tmp/bb6502_in         # keyboard input file the simulator polls (tb.v)

if [ $# -gt 0 ]; then
  tests=("$@")
else
  tests=()
  for f in tests/*.test; do tests+=("$(basename "$f" .test)"); done
fi

pass=0
fail=0
for t in "${tests[@]}"; do
  spec="tests/$t.test"
  echo "== $t"
  if [ ! -f "$spec" ]; then
    echo "   FAIL: no spec file $spec"; fail=$((fail + 1)); continue
  fi

  programs=$(sed -n 's/^programs: *//p' "$spec")
  seconds=$(sed -n 's/^seconds: *//p' "$spec")
  seconds=${seconds:-3}
  input=$(sed -n 's/^input: *//p' "$spec")

  # 1. Build the kernel and programs for this test
  log=$(mktemp)
  make clean >"$log" 2>&1
  if ! make TEST="$t" >>"$log" 2>&1; then
    echo "   FAIL: build failed (log: $log)"; fail=$((fail + 1)); continue
  fi
  rm -f "$log"

  # 2. Put this test's programs on the disk, at their LBAs
  set -- $programs
  while [ $# -ge 2 ]; do
    dd if="build/$1.bbx" of=build/disk.img bs=512 seek="$2" conv=notrunc status=none
    shift 2
  done

  # 3. Run the simulator headless for the test's time
  rm -f "$IN" "$GPU"; touch "$GPU"
  printf "%b" "$input" > "$IN"     # keys for the test (escapes like \r work)
  "$SIM" -fast -seconds "$seconds" >/dev/null 2>&1
  out=$(mktemp)
  tr -d '\000' < "$GPU" > "$out"

  # 4. Check the expectations
  ok=1
  while IFS= read -r line; do
    case "$line" in
      must:*)
        pat="${line#must: }"
        if ! grep -qF -- "$pat" "$out"; then
          echo "   FAIL: missing: $pat"; ok=0
        fi ;;
      mustnot:*)
        pat="${line#mustnot: }"
        if grep -qF -- "$pat" "$out"; then
          echo "   FAIL: must not appear: $pat"; ok=0
        fi ;;
      once:*)
        pat="${line#once: }"
        n=$(grep -cF -- "$pat" "$out")
        if [ "$n" -ne 1 ]; then
          echo "   FAIL: expected exactly one line with: $pat (found $n)"; ok=0
        fi ;;
      after:*)
        pat="${line#after: }"
        if ! sed -n '/Killed process/,$p' "$out" | grep -qF -- "$pat"; then
          echo "   FAIL: not seen after a kill: $pat"; ok=0
        fi ;;
    esac
  done < <(grep -E '^(must|mustnot|once|after):' "$spec")

  if [ $ok -eq 1 ]; then
    echo "   PASS"; pass=$((pass + 1))
  else
    echo "   output: $out"; fail=$((fail + 1))
  fi
done

echo
echo "passed: $pass   failed: $fail"
[ $fail -eq 0 ]
