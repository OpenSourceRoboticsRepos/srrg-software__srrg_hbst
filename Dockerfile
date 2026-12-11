# HBST (Hamming Distance Embedding Binary Search Tree, RA-L 2018) - header-only C++ library.
# Ubuntu 18.04 (GCC 7, OpenCV 3.2, Eigen 3.3, GoogleTest) = the era/platform upstream CI tested.
# No ROS, no GPU needed.
#
# Build:  docker build --progress=plain -t osrr/srrg-software__srrg_hbst:demo .
#
# Run the headless demo (unit tests + upstream examples + place-recognition demo on the 10 KITTI
# test images shipped with srrg_hbst_examples); ends with "[demo] RESULT: PASS|FAIL":
#         docker run --rm --cpus=3 -e NVIDIA_VISIBLE_DEVICES=void --name osrr_hbst \
#             osrr/srrg-software__srrg_hbst:demo
#
# Other entry points:
#         docker run --rm osrr/srrg-software__srrg_hbst:demo /hbst/docker/build/test_search
#         docker run --rm -v /my/images:/data osrr/srrg-software__srrg_hbst:demo \
#             /hbst/docker/build/hbst_vpr_demo /data     # expects image_00.pgm ... image_09.pgm
# GUI examples (score_images, match_features, tracker, ...) are built too, under
# /opt/srrg_hbst_examples/build/src; they need an X display (-e DISPLAY -v /tmp/.X11-unix:/tmp/.X11-unix).
FROM ubuntu:18.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake git ca-certificates \
        libgtest-dev libeigen3-dev libopencv-dev \
    && rm -rf /var/lib/apt/lists/*

# Ubuntu 18.04 ships GoogleTest as sources only: build and install the static libraries
RUN cd /usr/src/googletest && cmake -DCMAKE_BUILD_TYPE=Release . && make -j3 \
    && find . -name 'lib*.a' -exec cp {} /usr/lib/ \; && rm -rf /usr/src/googletest/build

# The library itself: header-only, installed with its own CMake install rule
COPY . /hbst
RUN cd /hbst && mkdir -p /tmp/hbst_install && cd /tmp/hbst_install && cmake /hbst && make install \
    && rm -rf /tmp/hbst_install

# Upstream example code (separate repository, pinned) incl. 10 KITTI test images (4.5 MB)
ARG EXAMPLES_COMMIT=1f5d632fc609078fc21989edb13586d6d4944af8
RUN git clone https://gitlab.com/srrg-software/srrg_hbst_examples.git /opt/srrg_hbst_examples \
    && cd /opt/srrg_hbst_examples && git checkout ${EXAMPLES_COMMIT} \
    && mkdir build && cd build && HBST_ROOT=/hbst cmake .. -DCMAKE_BUILD_TYPE=Release && make -j3

# Unit tests (plain-CMake port of the catkin_add_gtest targets) + headless demo
# (CMake 3.10 on 18.04: no "cmake -S/-B")
RUN mkdir -p /hbst/docker/build && cd /hbst/docker/build \
    && cmake .. -DCMAKE_BUILD_TYPE=Release && make -j3

WORKDIR /hbst
CMD ["/hbst/docker/demo/run_demo.sh"]
