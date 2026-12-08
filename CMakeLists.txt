cmake_minimum_required(VERSION 3.24)
project(FortniteVisualOverlay LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(WEBVIEW2_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/pkg/build/native/include")
set(WEBVIEW2_LIB "${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/pkg/build/native/x64/WebView2LoaderStatic.lib")

if(NOT EXISTS "${WEBVIEW2_INCLUDE_DIR}/WebView2.h" OR NOT EXISTS "${WEBVIEW2_LIB}")
  message(FATAL_ERROR "WebView2 SDK not found in third_party/webview2/pkg")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ui/dist/index.html")
  message(FATAL_ERROR "Embedded UI bundle ui/dist/index.html not found. Run npm run build in ui/ first.")
endif()

add_library(overlay_core STATIC
  src/hit_test.cpp
  src/hit_test_hook.cpp
  src/hotkey_manager.cpp
  src/layout_store.cpp
  src/screen_ocr.cpp
  src/window_tracker.cpp
  src/overlay_window.cpp
  src/webview_host.cpp
  src/demo_window.cpp
  src/app_controller.cpp
)

target_include_directories(overlay_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${WEBVIEW2_INCLUDE_DIR}"
)

target_compile_definitions(overlay_core PUBLIC
  UNICODE
  _UNICODE
  NOMINMAX
  WIN32_LEAN_AND_MEAN
)

if(MSVC)
  target_compile_options(overlay_core PRIVATE /W4 /utf-8 /EHsc)
endif()

target_link_libraries(overlay_core PUBLIC
  "${WEBVIEW2_LIB}"
  d3d11.lib
  dxgi.lib
  dcomp.lib
  dwmapi.lib
  shlwapi.lib
  shell32.lib
  user32.lib
  gdi32.lib
  ole32.lib
  advapi32.lib
  crypt32.lib
  comdlg32.lib
  windowsapp.lib
)

add_executable(FortniteOverlay WIN32
  src/main.cpp
  src/resources.rc
  src/app.manifest
)

set_source_files_properties(src/resources.rc PROPERTIES
  OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ui/dist/index.html"
)

target_link_libraries(FortniteOverlay PRIVATE overlay_core)

enable_testing()

add_executable(FortniteOverlayTests
  tests/overlay_tests.cpp
  src/resources.rc
  src/app.manifest
)

set_source_files_properties(src/resources.rc PROPERTIES
  OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ui/dist/index.html"
)

target_link_libraries(FortniteOverlayTests PRIVATE overlay_core windowscodecs.lib)

add_test(NAME OverlayTests COMMAND FortniteOverlayTests)
