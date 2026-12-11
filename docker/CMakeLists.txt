# Plain-CMake (no catkin) build of the HBST unit tests (tests/*.cpp, mirroring the
# upstream catkin_add_gtest targets) and of the headless HBST demo (docker/demo/hbst_vpr_demo.cpp).
cmake_minimum_required(VERSION 3.5)
project(srrg_hbst_replication CXX)

set(HBST_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." CACHE PATH "srrg_hbst source root")
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++11 -Wall -Werror -pedantic")

find_package(GTest REQUIRED)
find_package(Threads REQUIRED)
find_package(OpenCV REQUIRED core imgproc imgcodecs features2d)
find_package(Eigen3 QUIET)

include_directories(${HBST_ROOT} ${HBST_ROOT}/tests)
include_directories(SYSTEM ${GTEST_INCLUDE_DIRS} ${OpenCV_INCLUDE_DIRS})

# unit tests: same 4 targets as the upstream CMakeLists.txt / .gitlab-ci.yml
foreach(t search streaming)
  add_executable(test_${t} ${HBST_ROOT}/tests/test_${t}.cpp)
  target_link_libraries(test_${t} ${GTEST_LIBRARIES} Threads::Threads)
  add_executable(test_${t}_merging ${HBST_ROOT}/tests/test_${t}.cpp)
  target_link_libraries(test_${t}_merging ${GTEST_LIBRARIES} Threads::Threads)
endforeach()
target_compile_definitions(test_streaming_merging PRIVATE SRRG_MERGE_DESCRIPTORS)

# headless place-recognition demo on the KITTI test images of srrg_hbst_examples
add_executable(hbst_vpr_demo ${CMAKE_CURRENT_SOURCE_DIR}/demo/hbst_vpr_demo.cpp)
target_compile_definitions(hbst_vpr_demo PRIVATE SRRG_HBST_HAS_OPENCV)
target_compile_options(hbst_vpr_demo PRIVATE -mpopcnt)  # hardware popcount for HBST and the brute-force baseline alike
target_link_libraries(hbst_vpr_demo ${OpenCV_LIBS})
