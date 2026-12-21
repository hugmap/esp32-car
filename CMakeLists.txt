# For more information about build system see
# https://docs.espressif.com/projects/esp-idf/en/latest/api-guides/build-system.html
# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

set(PROJECT_VER "2.1.0")

# Add this line to disable the specific warning
add_compile_options(-Wno-missing-field-initializers)

# This repository supports only the 4 MB ESP32-C3 board.
set(IDF_TARGET "esp32c3" CACHE STRING "IDF target")
if(NOT IDF_TARGET STREQUAL "esp32c3")
    message(FATAL_ERROR "This firmware requires IDF_TARGET=esp32c3")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(xiaozhi)
