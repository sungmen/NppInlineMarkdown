cmake_minimum_required(VERSION 3.20)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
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

# Used to draw Mermaid diagrams, formulas and SVG images. The browser itself is part of Windows 11.
include(FetchContent)
FetchContent_Declare(webview2
  URL https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.4443.33/microsoft.web.webview2.1.0.4443.33.nupkg
  URL_HASH SHA512=88d0ce91b8921cd79f29564649972cea032ec8220077cef84cbfce223910574061e345590ded3c78117f0cd0350c05a7be742aa55c876e3d8b19d3f834aa7039
  DOWNLOAD_NAME webview2.zip)
FetchContent_MakeAvailable(webview2)

set(MARKDOWN_SOURCES src/markdown.cpp src/markdown_text.cpp src/markdown_heading.cpp src/markdown_table.cpp
  src/markdown_link.cpp src/markdown_lines.cpp src/markdown_html.cpp src/markdown_entity.cpp src/markdown_fence.cpp
  src/markdown_image.cpp src/html.cpp src/table.cpp src/marks.cpp)
add_library(NppInlineMarkdown SHARED
  src/encoding.cpp src/message_window.cpp src/editor.cpp src/document.cpp
  src/plugin.cpp src/language.cpp src/settings.cpp src/theme.cpp
  ${MARKDOWN_SOURCES}
  src/view.cpp src/view_text.cpp src/view_space.cpp src/view_fold.cpp src/view_rule.cpp
  src/overlay.cpp src/overlay_text.cpp src/overlay_heading.cpp src/overlay_table.cpp src/overlay_checkbox.cpp src/overlay_caret.cpp
  src/overlay_picture.cpp src/picture.cpp src/image.cpp src/web.cpp src/browser.cpp src/browser.rc
  src/link.cpp src/link_open.cpp
  src/custom_dialog.cpp src/custom_items.cpp src/custom_dialog.rc
  ${CMAKE_CURRENT_BINARY_DIR}/version.rc)
target_link_libraries(NppInlineMarkdown PRIVATE comctl32 comdlg32 imm32 d2d1 dwrite windowscodecs shlwapi ole32 version crypt32 winhttp
  ${webview2_SOURCE_DIR}/build/native/x64/WebView2LoaderStatic.lib)
target_include_directories(NppInlineMarkdown SYSTEM PRIVATE third_party ${webview2_SOURCE_DIR}/build/native/include)
set_property(SOURCE src/browser.rc PROPERTY OBJECT_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/browser.html;${CMAKE_CURRENT_SOURCE_DIR}/third_party/mermaid/mermaid.min.js;${CMAKE_CURRENT_SOURCE_DIR}/third_party/mathjax/tex-svg-full.js")
target_include_directories(NppInlineMarkdown PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
set_target_properties(NppInlineMarkdown PROPERTIES PREFIX "")

# Tests. The rules are in docs/BEHAVIOR.md. Turn off with cmake -DBUILD_TESTING=OFF.
include(CTest)
if(BUILD_TESTING)
  set(gtest_force_shared_crt OFF CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/releases/download/v1.17.0/googletest-1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    SYSTEM)
  FetchContent_MakeAvailable(googletest)

  function(add_unit_test name)
    add_executable(${name}_test ${ARGN})
    target_include_directories(${name}_test PRIVATE src ${CMAKE_CURRENT_BINARY_DIR})
    target_link_libraries(${name}_test PRIVATE GTest::gtest_main)
    add_test(NAME ${name} COMMAND ${name}_test)
  endfunction()
  file(GLOB MARKDOWN_TESTS CONFIGURE_DEPENDS test/unit/markdown_*.cpp)
  add_unit_test(markdown ${MARKDOWN_TESTS} ${MARKDOWN_SOURCES})
  add_unit_test(theme test/unit/theme_test.cpp src/theme.cpp)
  add_unit_test(table test/unit/table_test.cpp src/table.cpp src/html.cpp src/marks.cpp)
  add_unit_test(link test/unit/link_test.cpp src/link.cpp src/encoding.cpp)
  add_unit_test(web test/unit/web_test.cpp src/web.cpp src/message_window.cpp)
  target_link_libraries(web_test PRIVATE winhttp ws2_32)
  add_unit_test(spec test/unit/spec_test.cpp)
  target_compile_definitions(spec_test PRIVATE SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

  # Tests that run a real Notepad++ copied to a temporary folder. Turn on with cmake -DNPP_EXE=<path to notepad++.exe>.
  set(NPP_EXE "" CACHE FILEPATH "notepad++.exe used by the Notepad++ tests")
  if(NPP_EXE)
    file(TO_CMAKE_PATH "${NPP_EXE}" NPP_EXE_PATH)
    file(GLOB NOTEPAD_TESTS CONFIGURE_DEPENDS test/notepad/*.cpp)
    add_executable(notepad_test ${NOTEPAD_TESTS})
    target_include_directories(notepad_test PRIVATE src)
    target_include_directories(notepad_test SYSTEM PRIVATE third_party)
    target_link_libraries(notepad_test PRIVATE GTest::gtest ws2_32)
    target_compile_definitions(notepad_test PRIVATE NPP_EXE=L"${NPP_EXE_PATH}"
      PLUGIN_DLL=L"$<TARGET_FILE:NppInlineMarkdown>" TEST_OUTPUT="${CMAKE_CURRENT_BINARY_DIR}/test-output")
    add_dependencies(notepad_test NppInlineMarkdown)
    # Each group runs its own Notepad++, so they can run at the same time with ctest -j.
    foreach(suite Heading Fold Text Link Table Diagram Image Math Settings Plugin)
      add_test(NAME notepad.${suite} COMMAND notepad_test --gtest_filter=Real${suite}*)
      set_tests_properties(notepad.${suite} PROPERTIES TIMEOUT 180)
    endforeach()
  endif()
endif()
