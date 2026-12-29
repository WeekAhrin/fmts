cmake_minimum_required(VERSION 3.16)
project(fmts VERSION 1.0.0 LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(FMTS_IS_TOP_LEVEL ON)
else()
  set(FMTS_IS_TOP_LEVEL OFF)
endif()

option(FMTS_BUILD_TESTS "Build fmts unit tests" ${FMTS_IS_TOP_LEVEL})
option(FMTS_INSTALL "Enable install rules for fmts" ${FMTS_IS_TOP_LEVEL})
option(FMTS_ALLOW_FETCHCONTENT "Fetch GoogleTest via FetchContent when not found locally" ON)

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

  set(_FMTS_GTEST_TARGET "")
  set(_FMTS_GTEST_SOURCE_DIR "")
  if(TARGET GTest::gtest_main)
    set(_FMTS_GTEST_TARGET GTest::gtest_main)
  elseif(TARGET gtest_main)
    set(_FMTS_GTEST_TARGET gtest_main)
  else()
    find_package(GTest CONFIG QUIET)
    if(TARGET GTest::gtest_main)
      set(_FMTS_GTEST_TARGET GTest::gtest_main)
    endif()
  endif()

  if(NOT _FMTS_GTEST_SOURCE_DIR AND DEFINED googletest_SOURCE_DIR AND
     EXISTS "${googletest_SOURCE_DIR}/googletest/src/gtest-all.cc")
    set(_FMTS_GTEST_SOURCE_DIR "${googletest_SOURCE_DIR}")
  endif()

  if(NOT _FMTS_GTEST_TARGET)
    set(_fmts_gtest_candidates "${CMAKE_CURRENT_SOURCE_DIR}/../forma/third_party/googletest")
    if(DEFINED ENV{REFLET_CACHE_DIR} AND NOT "$ENV{REFLET_CACHE_DIR}" STREQUAL "")
      list(APPEND _fmts_gtest_candidates "$ENV{REFLET_CACHE_DIR}/deps/googletest-v1.17.0")
    endif()
    if(WIN32 AND DEFINED ENV{LOCALAPPDATA} AND NOT "$ENV{LOCALAPPDATA}" STREQUAL "")
      list(APPEND _fmts_gtest_candidates "$ENV{LOCALAPPDATA}/reflet/deps/googletest-v1.17.0")
    elseif(APPLE AND DEFINED ENV{HOME} AND NOT "$ENV{HOME}" STREQUAL "")
      list(APPEND _fmts_gtest_candidates "$ENV{HOME}/Library/Caches/reflet/deps/googletest-v1.17.0")
    elseif(DEFINED ENV{HOME} AND NOT "$ENV{HOME}" STREQUAL "")
      list(APPEND _fmts_gtest_candidates "$ENV{HOME}/.cache/reflet/deps/googletest-v1.17.0")
    endif()

    foreach(_fmts_gtest_dir IN LISTS _fmts_gtest_candidates)
      if(EXISTS "${_fmts_gtest_dir}/CMakeLists.txt")
        set(_FMTS_GTEST_SOURCE_DIR "${_fmts_gtest_dir}")
        break()
      endif()
    endforeach()

    if(_FMTS_GTEST_SOURCE_DIR)
      set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
      set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
      set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
      add_subdirectory("${_FMTS_GTEST_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/_googletest" EXCLUDE_FROM_ALL)
      set(_FMTS_GTEST_TARGET GTest::gtest_main)
    elseif(FMTS_ALLOW_FETCHCONTENT)
      include(FetchContent)
      set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
      set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
      set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
      FetchContent_Declare(googletest
        URL "https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
      )
      FetchContent_MakeAvailable(googletest)
      set(_FMTS_GTEST_SOURCE_DIR "${googletest_SOURCE_DIR}")
      set(_FMTS_GTEST_TARGET GTest::gtest_main)
    else()
      message(FATAL_ERROR "fmts: GoogleTest not found (enable FMTS_ALLOW_FETCHCONTENT or install GTest)")
    endif()
  endif()

  set(_FMTS_TEST_SOURCES
    tests/test_fmts_format.cpp
    tests/test_fmts_validation.cpp
  )

  add_executable(fmts_tests ${_FMTS_TEST_SOURCES})
  target_link_libraries(fmts_tests PRIVATE fmts::fmts ${_FMTS_GTEST_TARGET})
  if(MSVC)
    target_compile_options(fmts_tests PRIVATE /W4 /WX)
  else()
    target_compile_options(fmts_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
  endif()
  add_test(NAME fmts_tests COMMAND fmts_tests)

  if(NOT MSVC AND _FMTS_GTEST_SOURCE_DIR AND EXISTS "${_FMTS_GTEST_SOURCE_DIR}/googletest/src/gtest-all.cc")
    find_package(Threads QUIET)
    add_library(fmts_gtest_noexc STATIC
      "${_FMTS_GTEST_SOURCE_DIR}/googletest/src/gtest-all.cc"
      "${_FMTS_GTEST_SOURCE_DIR}/googletest/src/gtest_main.cc"
    )
    target_include_directories(fmts_gtest_noexc
      SYSTEM PUBLIC "${_FMTS_GTEST_SOURCE_DIR}/googletest/include"
      PRIVATE "${_FMTS_GTEST_SOURCE_DIR}/googletest"
    )
    target_compile_definitions(fmts_gtest_noexc
      PUBLIC GTEST_HAS_EXCEPTIONS=0 GTEST_HAS_RTTI=0
    )
    target_compile_options(fmts_gtest_noexc PRIVATE -fno-exceptions -fno-rtti)
    target_compile_features(fmts_gtest_noexc PUBLIC cxx_std_20)
    if(Threads_FOUND)
      target_link_libraries(fmts_gtest_noexc PUBLIC Threads::Threads)
    endif()

    add_executable(fmts_tests_noexc ${_FMTS_TEST_SOURCES})
    target_link_libraries(fmts_tests_noexc PRIVATE fmts::fmts fmts_gtest_noexc)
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
