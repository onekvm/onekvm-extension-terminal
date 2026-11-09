cmake_minimum_required(VERSION 3.16)
project(onekvm_terminal LANGUAGES CXX)

set(ONEKVM_EXTENSION_VERSION "0.0.0-dev" CACHE STRING
  "OneKVM extension version written to manifest.json")
set(ONEKVM_EXTENSION_ARCH "unknown" CACHE STRING
  "OneKVM target architecture written to manifest.json")
set(ONEKVM_TERMINAL_APP "terminal" CACHE STRING "Extension to package: terminal or codex")
if(NOT ONEKVM_TERMINAL_APP MATCHES "^(terminal|codex)$")
  message(FATAL_ERROR "ONEKVM_TERMINAL_APP must be terminal or codex")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(APP "onekvm-${ONEKVM_TERMINAL_APP}")
add_executable(${APP} src/main.cpp)
target_compile_options(${APP} PRIVATE -Wall -Wextra -Wpedantic -Werror)
if(ONEKVM_TERMINAL_APP STREQUAL "codex")
  target_compile_definitions(${APP} PRIVATE ONEKVM_CODEX=1)
  set(MANIFEST codex/manifest.json.in)
else()
  set(MANIFEST manifest.json.in)
endif()

set(VERSION "${ONEKVM_EXTENSION_VERSION}")
set(ARCH "${ONEKVM_EXTENSION_ARCH}")
configure_file(${MANIFEST} manifest.json @ONLY)

install(TARGETS ${APP} RUNTIME DESTINATION bin)
if(ONEKVM_TERMINAL_APP STREQUAL "codex")
  install(FILES web/dist/codex-tool.js web/dist/codex-page.js DESTINATION web)
else()
  install(FILES web/dist/page.js web/dist/terminal-tool.js DESTINATION web)
endif()
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/manifest.json" DESTINATION .)

include(CTest)
if(BUILD_TESTING)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  if(ONEKVM_TERMINAL_APP STREQUAL "codex")
    add_test(NAME codex-controller
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/codex-controller-test.py
              $<TARGET_FILE:onekvm-codex>)
  else()
    add_test(NAME controller-protocol
      COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/controller-test.sh
              $<TARGET_FILE:onekvm-terminal>)
    add_test(NAME terminal-websocket
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_SOURCE_DIR}/tests/terminal-test.py
              $<TARGET_FILE:onekvm-terminal>)
  endif()
endif()
