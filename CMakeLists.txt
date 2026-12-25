cmake_minimum_required(VERSION 3.16)
project(fmts VERSION 1.0.0 LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(FMTS_IS_TOP_LEVEL ON)
else()
  set(FMTS_IS_TOP_LEVEL OFF)
endif()

option(FMTS_BUILD_TESTS "Build fmts unit tests" ${FMTS_IS_TOP_LEVEL})
option(FMTS_INSTALL "Enable install rules for fmts" ${FMTS_IS_TOP_LEVEL})

add_library(fmts INTERFACE)
add_library(fmts::fmts ALIAS fmts)

target_include_directories(fmts
  INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_compile_features(fmts INTERFACE cxx_std_20)

if(FMTS_BUILD_TESTS)
  enable_testing()

  add_executable(fmts_tests tests/test_fmts.cpp)
  target_link_libraries(fmts_tests PRIVATE fmts::fmts)
  if(MSVC)
    target_compile_options(fmts_tests PRIVATE /W4 /WX)
  else()
    target_compile_options(fmts_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
  add_test(NAME fmts_tests COMMAND fmts_tests)

  if(NOT MSVC)
    add_executable(fmts_tests_noexc tests/test_fmts.cpp)
    target_link_libraries(fmts_tests_noexc PRIVATE fmts::fmts)
    target_compile_options(fmts_tests_noexc PRIVATE -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic -Werror)
    add_test(NAME fmts_tests_noexc COMMAND fmts_tests_noexc)
  endif()
endif()

if(FMTS_INSTALL)
  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)

  install(TARGETS fmts EXPORT fmtsTargets)
  install(DIRECTORY include/fmts DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

  install(EXPORT fmtsTargets
    FILE fmtsTargets.cmake
    NAMESPACE fmts::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/fmts
  )

  configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/fmtsConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/fmtsConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/fmts
  )

  write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/fmtsConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
    ARCH_INDEPENDENT
  )

  install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/fmtsConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/fmtsConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/fmts
  )
endif()
