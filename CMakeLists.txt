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

# x64, x86 or arm64, chosen with cmake -A x64, -A Win32 or -A ARM64. The plugin must match its Notepad++.
string(TOLOWER "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}" ARCH)

configure_file(src/version.rc.in version.rc @ONLY)
# Build src/settings/rendercustom.json in as the default settings.
file(READ src/settings/rendercustom.json DEFAULT_THEME_JSON)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/settings/rendercustom.json)
configure_file(src/settings/default_theme.h.in default_theme.h @ONLY)

# Used to draw Mermaid diagrams, formulas and SVG images. The browser itself is part of Windows 11.
include(FetchContent)
FetchContent_Declare(webview2
  URL https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.4443.33/microsoft.web.webview2.1.0.4443.33.nupkg
  URL_HASH SHA512=88d0ce91b8921cd79f29564649972cea032ec8220077cef84cbfce223910574061e345590ded3c78117f0cd0350c05a7be742aa55c876e3d8b19d3f834aa7039
  DOWNLOAD_NAME webview2.zip)
FetchContent_MakeAvailable(webview2)

# Does not depend on Notepad++ or Scintilla.
set(MARKDOWN_SOURCES
  src/markdown/markdown.cpp src/markdown/block.cpp src/markdown/entity.cpp src/markdown/fence.cpp src/markdown/heading.cpp src/markdown/html.cpp
  src/markdown/image.cpp src/markdown/link.cpp src/markdown/marks.cpp src/markdown/paragraph.cpp src/markdown/references.cpp
  src/markdown/table.cpp src/markdown/text.cpp)
add_library(NppInlineMarkdown SHARED
  src/plugin.cpp
  src/common/encoding.cpp src/common/message_window.cpp
  src/editor/editor.cpp src/editor/space.cpp
  src/link/address.cpp src/link/open.cpp
  ${MARKDOWN_SOURCES}
  src/media/browser.cpp src/media/browser.rc src/media/image.cpp src/media/picture.cpp src/media/web.cpp
  src/notepad/document.cpp src/notepad/language.cpp
  src/overlay/overlay.cpp src/overlay/canvas.cpp src/overlay/caret.cpp src/overlay/checkbox.cpp src/overlay/heading.cpp
  src/overlay/picture.cpp src/overlay/selection.cpp src/overlay/table.cpp src/overlay/text.cpp
  src/settings/settings.cpp src/settings/dialog.cpp src/settings/dialog.rc src/settings/items.cpp src/settings/theme.cpp
  src/view/view.cpp src/view/fold.cpp src/view/rule.cpp src/view/space.cpp src/view/text.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/version.rc)
target_link_libraries(NppInlineMarkdown PRIVATE comctl32 comdlg32 imm32 d2d1 dwrite windowscodecs shlwapi ole32 version crypt32 winhttp
  ${webview2_SOURCE_DIR}/build/native/${ARCH}/WebView2LoaderStatic.lib)
target_include_directories(NppInlineMarkdown SYSTEM PRIVATE third_party ${webview2_SOURCE_DIR}/build/native/include)
set_property(SOURCE src/media/browser.rc PROPERTY OBJECT_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/media/browser.html;${CMAKE_CURRENT_SOURCE_DIR}/third_party/mermaid/mermaid.min.js;${CMAKE_CURRENT_SOURCE_DIR}/third_party/mathjax/tex-svg-full.js")
target_include_directories(NppInlineMarkdown PRIVATE src ${CMAKE_CURRENT_BINARY_DIR})
set_target_properties(NppInlineMarkdown PROPERTIES PREFIX "")

# The zip files of a release, in dist: cmake --build build --config Release --target release
add_custom_target(release
  COMMAND ${CMAKE_COMMAND} -DDLL=$<TARGET_FILE:NppInlineMarkdown> -DARCH=${ARCH} -DVERSION=${PROJECT_VERSION} -DOUT=${CMAKE_CURRENT_SOURCE_DIR}/dist
    -DWORK=${CMAKE_CURRENT_BINARY_DIR}/package -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/release.cmake
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} VERBATIM)
add_dependencies(release NppInlineMarkdown)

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
  add_unit_test(theme test/unit/theme_test.cpp src/settings/theme.cpp)
  add_unit_test(table test/unit/table_test.cpp ${MARKDOWN_SOURCES})
  add_unit_test(link test/unit/link_test.cpp src/link/address.cpp src/common/encoding.cpp)
  add_unit_test(web test/unit/web_test.cpp src/media/web.cpp src/common/message_window.cpp)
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
    # The groups that draw in the browser can use the visible desktop instead, one at a time so that they do not take the focus from each other.
    option(NPP_BROWSER_ON_USER_DESKTOP "Run the tests that need WebView2 on the visible desktop, for Windows Server" OFF)
    if(NPP_BROWSER_ON_USER_DESKTOP)
      set_tests_properties(notepad.Diagram notepad.Image notepad.Math PROPERTIES ENVIRONMENT NPP_TEST_DESKTOP=user RESOURCE_LOCK desktop)
    endif()
  endif()
endif()
