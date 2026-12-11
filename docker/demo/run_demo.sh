#!/usr/bin/env bash
# Headless HBST demo: (1) the 4 upstream gtest unit-test binaries, (2) the GUI-free upstream
# examples of srrg_hbst_examples (match, match_incremental, match_probabilistic), (3) the
# place-recognition demo docker/demo/hbst_vpr_demo.cpp on the bundled KITTI test images.
# Prints "[demo] RESULT: PASS|FAIL" and exits 0|1.
set -u
BUILD=/hbst/docker/build
EX=/opt/srrg_hbst_examples
fail=0
step() { echo; echo "[demo] ==== $* ===="; }

step "unit tests (tests/test_search.cpp, tests/test_streaming.cpp, with and without SRRG_MERGE_DESCRIPTORS)"
cd "$(mktemp -d)"   # test_streaming writes database.hbst to the working directory
for t in test_search test_search_merging test_streaming test_streaming_merging; do
  "$BUILD/$t" > "/tmp/$t.log" 2>&1; rc=$?
  tail -n 3 "/tmp/$t.log"
  if [[ $rc -eq 0 ]]; then echo "[demo] $t: OK"; else echo "[demo] $t: FAILED (exit $rc)"; fail=1; fi
done

step "upstream examples without GUI (srrg_hbst_examples)"
for e in match match_incremental match_probabilistic; do
  if timeout 300 "$EX/build/src/$e" > "/tmp/$e.log" 2>&1; then
    tail -n 3 "/tmp/$e.log"; echo "[demo] example $e: OK"
  else
    tail -n 20 "/tmp/$e.log"; echo "[demo] example $e: FAILED"; fail=1
  fi
done

step "HBST place recognition on the KITTI test images (docker/demo/hbst_vpr_demo.cpp)"
"$BUILD/hbst_vpr_demo" "$EX/test_images" /tmp/hbst_demo_database.hbst | tee /tmp/vpr.log
[[ ${PIPESTATUS[0]} -eq 0 ]] || fail=1

echo
if [[ $fail -eq 0 ]]; then echo "[demo] RESULT: PASS"; exit 0; else echo "[demo] RESULT: FAIL"; exit 1; fi
