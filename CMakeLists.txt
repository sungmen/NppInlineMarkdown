cmake_minimum_required(VERSION 3.20)
project(NppInlineMarkdown VERSION 0.1.0 LANGUAGES CXX RC)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
if(MSVC)
  add_compile_options(/utf-8 /W4)
endif()

configure_file(src/version.rc.in version.rc @ONLY)
# Build src/rendercustom.json in as the default settings.
file(READ src/rendercustom.json DEFAULT_THEME_JSON)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/rendercustom.json)
configure_file(src/default_theme.h.in default_theme.h @ONLY)

set(MARKDOWN_SOURCES src/markdown.cpp src/markdown_text.cpp src/markdown_heading.cpp src/markdown_table.cpp
  src/markdown_link.cpp src/markdown_lines.cpp src/markdown_html.cpp src/markdown_entity.cpp src/html.cpp src/table.cpp)
add_library(NppInlineMarkdown SHARED
  src/plugin.cpp src/language.cpp src/settings.cpp src/theme.cpp
  ${MARKDOWN_SOURCES}
  src/view.cpp src/view_text.cpp src/view_heading.cpp src/view_fold.cpp src/view_rule.cpp
  src/overlay.cpp src/overlay_text.cpp src/overlay_heading.cpp src/overlay_table.cpp src/overlay_checkbox.cpp
  src/link.cpp src/link_open.cpp
  src/custom_dialog.cpp src/custom_items.cpp src/custom_dialog.rc
  ${CMAKE_CURRENT_BINARY_DIR}/version.rc)
target_link_libraries(NppInlineMarkdown PRIVATE comctl32 comdlg32 d2d1 dwrite)
target_include_directories(NppInlineMarkdown SYSTEM PRIVATE third_party)
target_include_directories(NppInlineMarkdown PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
set_target_properties(NppInlineMarkdown PROPERTIES PREFIX "")

# Tests. The rules are in docs/BEHAVIOR.md. Turn off with cmake -DBUILD_TESTING=OFF.
include(CTest)
if(BUILD_TESTING)
  include(FetchContent)
  set(gtest_force_shared_crt OFF CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/releases/download/v1.17.0/googletest-1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    SYSTEM)
  FetchContent_MakeAvailable(googletest)

  function(add_unit_test name)
    add_executable(${name}_test test/${name}_test.cpp ${ARGN})
    target_include_directories(${name}_test PRIVATE src ${CMAKE_CURRENT_BINARY_DIR})
    target_link_libraries(${name}_test PRIVATE GTest::gtest_main)
    add_test(NAME ${name} COMMAND ${name}_test)
  endfunction()
  add_unit_test(markdown ${MARKDOWN_SOURCES})
  add_unit_test(theme src/theme.cpp)
  add_unit_test(table src/table.cpp src/html.cpp)
  add_unit_test(link src/link.cpp)
  add_unit_test(spec)
  target_compile_definitions(spec_test PRIVATE SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

  # Tests that run a real Notepad++ copied to a temporary folder. Turn on with cmake -DNPP_EXE=<path to notepad++.exe>.
  set(NPP_EXE "" CACHE FILEPATH "notepad++.exe used by the Notepad++ tests")
  if(NPP_EXE)
    file(TO_CMAKE_PATH "${NPP_EXE}" NPP_EXE_PATH)
    add_executable(notepad_test test/notepad_test.cpp test/notepad.cpp)
    target_include_directories(notepad_test PRIVATE src)
    target_include_directories(notepad_test SYSTEM PRIVATE third_party)
    target_link_libraries(notepad_test PRIVATE GTest::gtest)
    target_compile_definitions(notepad_test PRIVATE NPP_EXE=L"${NPP_EXE_PATH}"
      PLUGIN_DLL=L"$<TARGET_FILE:NppInlineMarkdown>" TEST_OUTPUT="${CMAKE_CURRENT_BINARY_DIR}/test-output")
    add_dependencies(notepad_test NppInlineMarkdown)
    # Each group runs its own Notepad++, so they can run at the same time with ctest -j.
    foreach(suite Heading Fold Text Table Settings Plugin)
      add_test(NAME notepad.${suite} COMMAND notepad_test --gtest_filter=Real${suite}*)
      set_tests_properties(notepad.${suite} PROPERTIES TIMEOUT 180)
    endforeach()
  endif()
endif()
