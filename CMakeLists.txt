cmake_minimum_required(VERSION 3.16)
project(onekvm_terminal LANGUAGES CXX)

set(ONEKVM_EXTENSION_VERSION "0.0.0-dev" CACHE STRING
  "OneKVM extension version written to manifest.json")
set(ONEKVM_EXTENSION_ARCH "unknown" CACHE STRING
  "OneKVM target architecture written to manifest.json")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(onekvm-terminal src/main.cpp)
target_compile_options(onekvm-terminal PRIVATE -Wall -Wextra -Wpedantic -Werror)

set(VERSION "${ONEKVM_EXTENSION_VERSION}")
set(ARCH "${ONEKVM_EXTENSION_ARCH}")
configure_file(manifest.json.in manifest.json @ONLY)

install(TARGETS onekvm-terminal RUNTIME DESTINATION bin)
install(FILES
  web/dist/page.js
  web/dist/terminal-tool.js
  DESTINATION web)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/manifest.json" DESTINATION .)

include(CTest)
if(BUILD_TESTING)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  add_test(NAME controller-protocol
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/controller-test.sh
            $<TARGET_FILE:onekvm-terminal>)
  add_test(NAME terminal-websocket
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/terminal-test.py
            $<TARGET_FILE:onekvm-terminal>)
endif()
