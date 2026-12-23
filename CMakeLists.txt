cmake_minimum_required(VERSION 3.24)
project(SecondScreenMap VERSION 0.1.0 LANGUAGES C CXX)

if(NOT EXISTS "${CMAKE_SOURCE_DIR}/extern/CommonLibSSE-NG/extern/openvr/headers")
	message(FATAL_ERROR "Submodules are missing. Run: git submodule update --init --recursive")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(BUILD_TESTS OFF CACHE BOOL "Skip CommonLibSSE-NG's own tests" FORCE)
add_subdirectory(extern/CommonLibSSE-NG EXCLUDE_FROM_ALL)

add_subdirectory(plugin)
add_subdirectory(app)
add_subdirectory(tests)
