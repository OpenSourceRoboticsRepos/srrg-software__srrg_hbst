---
venue: RAL
year: 2018
repo: srrg-software__srrg_hbst
url: https://gitlab.com/srrg-software/srrg_hbst
commit: 00faba7
paper: "HBST: A Hamming Distance Embedding Binary Search Tree for Feature-Based Visual Place Recognition"
languages: C++
ros: none (optional catkin/ROS Kinetic-Melodic packaging, not needed)
upstream_docker: none
replication_files: CLAUDE.md, Dockerfile, docker/CMakeLists.txt, docker/demo/run_demo.sh, docker/demo/hbst_vpr_demo.cpp
base_image: ubuntu:18.04
gpu_required: "no"
data: downloaded (10 KITTI test images from the upstream srrg_hbst_examples repo, 4.5 MB, cloned at build time)
demo: 4 upstream gtest binaries + 3 GUI-free upstream examples + headless HBST place-recognition demo (sequential VPR with loop closure, relocalization of perturbed queries vs brute force, write/read) on the KITTI test images
run_command: docker build -t osrr/srrg-software__srrg_hbst:demo . && docker run --rm --cpus=3 -e NVIDIA_VISIBLE_DEVICES=void osrr/srrg-software__srrg_hbst:demo
result: success
result_detail: "gtest 4/4 binaries (8 tests) passed; examples match/match_incremental/match_probabilistic ran; VPR sequential+loop closure 9/9, relocalization 10/10; HBST 5.9 ms vs brute force 718 ms per query (x121) with 74% of brute-force matches; serialization 10/10"
fixes: plain-CMake port of the catkin-only gtest targets; GoogleTest built from /usr/src/googletest on 18.04; examples repo cloned at a pinned commit; headless demo written because the upstream OpenCV examples block on cv::imshow/waitKey(0)
image_size: 1.03 GB
build_minutes: 1.5
work_minutes: 45
date: "2026-12-11"
---

## Summary

HBST is a header-only C++11 library for binary-descriptor search in a Hamming-distance-embedding binary tree,
used for visual place recognition (VPR). There was no upstream Docker file; I added a `Dockerfile` (Ubuntu
18.04, OpenCV 3.2, the platform upstream CI tested) that installs the headers, builds the upstream unit
tests without catkin, and builds the separate upstream example repository (`srrg_hbst_examples`, pinned),
which brings 10 KITTI test images. The default `docker run` runs the unit tests, three GUI-free upstream
examples, and a headless VPR demo on the KITTI images. Everything passes. HBST finds the correct place in
every query and is about 120 times faster than exhaustive brute-force matching. It keeps about 74% of the
brute-force matches, the speed/recall trade-off the paper describes.

## Repository

- gitlab.com/srrg-software/srrg_hbst, commit 00faba7 ("bsd-3-license"); BSD-3.
- `srrg_hbst/types/` (matchable, node, tree, match), `srrg_hbst/types_probabilistic/` (Eigen variants),
  `tests/` (gtest: `test_search.cpp`, `test_streaming.cpp`), `CMakeLists.txt` (install rule + catkin-only
  gtest targets), `.gitlab-ci.yml` (catkin builds on osrf/ros Kinetic/Melodic images).
- Example code and test images are in a separate repo: gitlab.com/srrg-software/srrg_hbst_examples
  (used at commit 1f5d632).
- No neural networks, no GPU code, ROS optional.

## Steps

1. Read the README, CMakeLists.txt, .gitlab-ci.yml and tests. The unit tests are only built under catkin
   (`catkin_add_gtest`). I wrote `docker/CMakeLists.txt` to build the same 4 targets (`test_search`,
   `test_search_merging`, `test_streaming`, `test_streaming_merging` with `SRRG_MERGE_DESCRIPTORS`) with
   plain CMake and GoogleTest. Ubuntu 18.04's `libgtest-dev` ships sources only, so the Dockerfile builds
   them in `/usr/src/googletest`.
2. Cloned `srrg_hbst_examples`. Its CMake builds against `HBST_ROOT` without ROS, and all 12 OpenCV/Eigen
   examples compile with `-Wall -Werror` on GCC 7 / OpenCV 3.2. Most OpenCV examples (`score_images`,
   `match_features*`, `tracker`, `writer`/`reader`) call `cv::imshow` + `cv::waitKey(0)`, so they need a
   display and key presses. The demo runs only the GUI-free ones (`match`, `match_incremental`,
   `match_probabilistic`). It reimplements what `score_images`/`writer`/`reader` do, headless, in
   `docker/demo/hbst_vpr_demo.cpp`.
3. First build: `cmake -S/-B` is not supported by CMake 3.10 (18.04); the fallback `mkdir build && cmake ..`
   worked, and I then made it the only path.
4. First demo run seemed to hang: stdout was fully buffered through `tee`, and the OpenCV 3.2 `BFMatcher`
   baseline took about 27 s per query (7.5k x 77k ORB descriptors). I made stdout line-buffered and replaced
   the baseline with a plain popcount nearest-neighbour scan (`-mpopcnt` for both HBST and the baseline):
   about 0.7 s per query.
5. The first run also flagged query 09 as a miss: `image_09.pgm` is a byte-identical copy of `image_00.pgm`
   (same md5). It is a built-in loop closure, and HBST correctly returned image 00 with matching ratio 1.000.
   I changed the expected answer to 00 and accept 00/09 as the same place in the relocalization part.
6. Clean `--no-cache` rebuild (1 min 20 s, base image cached), then a final run: PASS.

## Result

Output of `docker run --rm --cpus=3 -e NVIDIA_VISIBLE_DEVICES=void osrr/srrg-software__srrg_hbst:demo`
(per-image feature lines omitted):

```

[demo] ==== unit tests (tests/test_search.cpp, tests/test_streaming.cpp, with and without SRRG_MERGE_DESCRIPTORS) ====
[  PASSED  ] 2 tests.
[demo] test_search: OK
[  PASSED  ] 2 tests.
[demo] test_search_merging: OK
[  PASSED  ] 2 tests.
[demo] test_streaming: OK
[  PASSED  ] 2 tests.
[demo] test_streaming_merging: OK

[demo] ==== upstream examples without GUI (srrg_hbst_examples) ====
lazy matches: 7/5000
       ratio: 0.0014
successfully matched descriptors: 475
[demo] example match: OK
queried tree
querying tree - getting results for all images
queried tree
[demo] example match_incremental: OK
successfully matched descriptors: 474
matching ratio: 0.0948
matching ratio lazy: 0.002
[demo] example match_probabilistic: OK

[demo] ==== HBST place recognition on the KITTI test images (docker/demo/hbst_vpr_demo.cpp) ====

[demo] Part A: sequential place recognition (query, then add)
[demo]   query 01 -> best ref 00 (ratio 0.272, 2010 matches), 2nd -  OK
[demo]   query 02 -> best ref 01 (ratio 0.243, 1858 matches), 2nd 00 (ratio 0.140)  OK
[demo]   query 03 -> best ref 02 (ratio 0.233, 1813 matches), 2nd 01 (ratio 0.131)  OK
[demo]   query 04 -> best ref 03 (ratio 0.218, 1708 matches), 2nd 02 (ratio 0.123)  OK
[demo]   query 05 -> best ref 04 (ratio 0.209, 1667 matches), 2nd 03 (ratio 0.116)  OK
[demo]   query 06 -> best ref 05 (ratio 0.211, 1682 matches), 2nd 04 (ratio 0.121)  OK
[demo]   query 07 -> best ref 06 (ratio 0.196, 1584 matches), 2nd 05 (ratio 0.110)  OK
[demo]   query 08 -> best ref 07 (ratio 0.187, 1477 matches), 2nd 06 (ratio 0.099)  OK
[demo]   query 09 -> best ref 00 (ratio 1.000, 7346 matches), 2nd 01 (ratio 0.210)  OK
[demo]   Part A: 9/9 queries matched the expected reference (previous frame, loop closure 09->00); mean query 2.67 ms, mean add 3.04 ms

[demo] Part B: relocalization of perturbed queries in the full database
[demo]   query 00': HBST top-1 00 (ratio 0.386, 3526 matches, 6.0 ms) OK | brute-force top-1 00 (4888 NN matches, 689.9 ms)
[demo]   query 01': HBST top-1 01 (ratio 0.388, 3513 matches, 5.7 ms) OK | brute-force top-1 01 (4722 NN matches, 686.1 ms)
[demo]   query 02': HBST top-1 02 (ratio 0.392, 3666 matches, 5.8 ms) OK | brute-force top-1 02 (4889 NN matches, 709.7 ms)
[demo]   query 03': HBST top-1 03 (ratio 0.393, 3761 matches, 5.9 ms) OK | brute-force top-1 03 (5039 NN matches, 726.6 ms)
[demo]   query 04': HBST top-1 04 (ratio 0.392, 3769 matches, 6.1 ms) OK | brute-force top-1 04 (5006 NN matches, 728.5 ms)
[demo]   query 05': HBST top-1 05 (ratio 0.397, 3845 matches, 6.0 ms) OK | brute-force top-1 05 (5106 NN matches, 733.0 ms)
[demo]   query 06': HBST top-1 06 (ratio 0.402, 3910 matches, 6.1 ms) OK | brute-force top-1 06 (5096 NN matches, 734.5 ms)
[demo]   query 07': HBST top-1 07 (ratio 0.398, 3855 matches, 6.0 ms) OK | brute-force top-1 07 (5209 NN matches, 731.2 ms)
[demo]   query 08': HBST top-1 08 (ratio 0.377, 3687 matches, 5.9 ms) OK | brute-force top-1 08 (5109 NN matches, 741.0 ms)
[demo]   query 09': HBST top-1 00 (ratio 0.386, 3546 matches, 5.8 ms) OK | brute-force top-1 00 (4896 NN matches, 696.4 ms)
[demo]   Part B: HBST top-1 10/10 (mean query 5.93 ms); on the same 10 queries: brute force top-1 10/10, mean query HBST 5.93 ms vs brute force 717.7 ms (speed-up x121), correct-place matches HBST 37078 vs brute force 49960 (74%)

[demo] Part C: write / read database (/tmp/hbst_demo_database.hbst)
[demo]   Part C: database reloaded with 10 images, 10/10 queries give identical top-1 results

[demo] SUMMARY: sequential+loop closure 9/9, relocalization 10/10 (brute force 10/10), serialization 10/10, HBST speed-up over brute force x121
[demo] hbst_vpr_demo RESULT: PASS

[demo] RESULT: PASS
```

## How to reproduce

```bash
git clone -b osrr-replication https://github.com/OpenSourceRoboticsRepos/srrg-software__srrg_hbst.git
cd srrg-software__srrg_hbst
docker build --progress=plain -t osrr/srrg-software__srrg_hbst:demo .
docker run --rm --cpus=3 osrr/srrg-software__srrg_hbst:demo           # ends with [demo] RESULT: PASS
# individual pieces
docker run --rm osrr/srrg-software__srrg_hbst:demo /hbst/docker/build/test_search
docker run --rm -v <images>:/data osrr/srrg-software__srrg_hbst:demo \
    /hbst/docker/build/hbst_vpr_demo /data      # needs image_00.pgm ... image_09.pgm
```

The build clones gitlab.com/srrg-software/srrg_hbst_examples (commit 1f5d632, build-arg `EXAMPLES_COMMIT`).
On a host whose default Docker runtime is nvidia, add `-e NVIDIA_VISIBLE_DEVICES=void`; no GPU is used.

## Limitations / notes

- The paper's large-scale benchmarks (KITTI, St. Lucia, Oxford, Nordland, ... with precision/recall curves
  against FLANN-LSH, DBoW2, etc.) are not in the repository and were not run. The demo is a small-scale check
  of the same property on 10 KITTI frames: correct top-1 places, about 120 times faster than exhaustive search,
  with a partial loss of matches (74% of brute-force matches kept).
- The brute-force baseline is a single-threaded popcount scan written for the demo, not an optimized library.
- The GUI examples (`score_images`, `match_features`, `match_features_incremental`, `match_subclasses_incremental`,
  `tracker`, `recognizer`, `writer`, `reader`, `stress_test`) are built in `/opt/srrg_hbst_examples/build/src`
  but not run: they need X11 and key presses. QGLViewer smoother examples and the ROS node were not built.
- No upstream files were modified.
