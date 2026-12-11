# CLAUDE.md

## What this is

HBST (Schlegel, Grisetti, "HBST: A Hamming Distance Embedding Binary Search Tree for Feature-Based Visual
Place Recognition", RA-L 3(4) 2018, DOI 10.1109/LRA.2018.2856542): a header-only C++11 library (~1000 lines)
that stores binary descriptors (e.g. ORB/BRIEF, 256 bit) of many images in one binary search tree. Each node
splits on a single descriptor bit (chosen so that the matchables are split as evenly as possible), so a query
descends to one leaf and is compared only with that leaf's descriptors: approximate nearest-neighbour search
that is orders of magnitude faster than brute force, with per-image scores (matching ratio) for visual place
recognition / loop closing, incremental insertion of new images and (optionally) merging of near-identical
descriptors. Repo: gitlab.com/srrg-software/srrg_hbst, commit 00faba7. Example code lives in a separate
repository, gitlab.com/srrg-software/srrg_hbst_examples (with 10 KITTI test images).

## Layout

- `srrg_hbst/types/` - `binary_matchable.hpp` (descriptor as `std::bitset` + image/object ids),
  `binary_node.hpp` (bit selection, leaf spawning, `maximum_partitioning`, `maximum_leaf_size`),
  `binary_tree.hpp` (`BinaryTree<Node>`: `add`, `train`, `match` (per-image `MatchVectorMap`),
  `getScorePerImage`, `getMatchingRatio[Lazy]`, `matchAndAdd`, `write`/`read` serialization,
  `getMatchables(cv::Mat, ...)` with `-DSRRG_HBST_HAS_OPENCV`), `binary_match.hpp`.
  Typedefs `BinaryTree128/256/488/512<ObjectType>`.
- `srrg_hbst/types_probabilistic/` - Eigen-based probabilistic matchable/node variants (`-DSRRG_HBST_HAS_EIGEN`).
- `tests/` - gtest: `test_search.cpp` (identical and noisy synthetic descriptors), `test_streaming.cpp`
  (write/read with hard-coded ground truth), `test_fixture.hpp`.
- `CMakeLists.txt` - install rule (headers to /usr/local/include) + catkin-only gtest targets
  (`test_search[_merging]`, `test_streaming[_merging]`); `package.xml` (catkin); `.gitlab-ci.yml` (Kinetic/Melodic CI).
- Compile flag `SRRG_MERGE_DESCRIPTORS`: merge identical descriptors (more compact tree, for lifelong VPR).

## Build / use (upstream)

Header-only: `cmake . && sudo make install`, or `include_directories($HBST_ROOT)`, or symlink into a catkin
workspace. Unit tests are built only under catkin (`catkin build srrg_hbst --catkin-make-args tests`).
The examples repo builds with `HBST_ROOT=/path/to/srrg_hbst cmake ..` (OpenCV 2/3, optional Eigen/QGLViewer/ROS);
most OpenCV examples open `cv::imshow` windows and wait for key presses.

## Docker (replication)

- `Dockerfile` - Ubuntu 18.04 (GCC 7, OpenCV 3.2, Eigen 3.3, GoogleTest built from /usr/src/googletest);
  installs the headers, clones `srrg_hbst_examples` at pinned commit 1f5d632 into `/opt/srrg_hbst_examples`
  and builds all its examples, then builds `docker/CMakeLists.txt` into `/hbst/docker/build`.
- `docker/CMakeLists.txt` - plain-CMake port of the 4 catkin gtest targets + `hbst_vpr_demo`.
- `docker/demo/hbst_vpr_demo.cpp` - headless place-recognition demo on the 10 KITTI test images
  (FAST + ORB-256, threshold 25 as in the examples): A) sequential query-then-add, best reference must be the
  previous frame (image_09 is a byte copy of image_00: loop closure); B) relocalization of photometrically
  perturbed + shifted queries in the full database, compared with exhaustive popcount brute force (time and
  number of matches); C) write/read of the database and re-query.
- `docker/demo/run_demo.sh` (default CMD) - unit tests, GUI-free examples (`match`, `match_incremental`,
  `match_probabilistic`), then the VPR demo; ends with `[demo] RESULT: PASS|FAIL`.

```bash
docker build --progress=plain -t osrr/srrg-software__srrg_hbst:demo .
docker run --rm --cpus=3 -e NVIDIA_VISIBLE_DEVICES=void --name osrr_hbst osrr/srrg-software__srrg_hbst:demo
```

Observed: 4/4 test binaries pass (8 tests), 3 examples run, VPR 9/9 sequential + loop closure, 10/10
relocalization, HBST ~6 ms vs brute force ~720 ms per query (x120) with 74% of the brute-force matches.
No GPU, no ROS needed.

<!-- osrr-prebuilt-image -->
- Prebuilt image (instead of building): the fork's GitHub Actions workflow (`.github/workflows/osrr-docker.yml`)
  builds this Dockerfile on every push to `osrr-replication` and publishes it as a public package (linux/amd64):
  `docker pull ghcr.io/opensourceroboticsrepos/srrg-software__srrg_hbst:demo`
  `docker tag ghcr.io/opensourceroboticsrepos/srrg-software__srrg_hbst:demo osrr/srrg-software__srrg_hbst:demo`
  then use the same `docker run` command as above. The demo itself still runs locally (data/GPU as noted above).
