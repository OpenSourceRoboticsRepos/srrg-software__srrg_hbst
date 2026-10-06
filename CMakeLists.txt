cmake_minimum_required(VERSION 3.16)
project(srrg_hbst VERSION 1.0 LANGUAGES CXX)

# header only
add_library(srrg_hbst INTERFACE)
target_include_directories(srrg_hbst INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
  $<INSTALL_INTERFACE:include/srrg_hbst>)

# ---- install ----
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

install(TARGETS srrg_hbst EXPORT srrg_hbstTargets)

install(DIRECTORY srrg_hbst
  DESTINATION include/srrg_hbst
  FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp")

install(EXPORT srrg_hbstTargets
  NAMESPACE   srrg_hbst::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/srrg_hbst)

configure_package_config_file(cmake/srrg_hbstConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/srrg_hbstConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/srrg_hbst)

write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/srrg_hbstConfigVersion.cmake
  COMPATIBILITY SameMajorVersion
  ARCH_INDEPENDENT)

install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/srrg_hbstConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/srrg_hbstConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/srrg_hbst)
