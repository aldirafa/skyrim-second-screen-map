cmake_minimum_required(VERSION 3.24)
project(SecondScreenMap VERSION 0.9.0 LANGUAGES C CXX)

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

# Everything the GPL and the libraries' licenses ask to pass on with the program.
set(LICENSES SKSE/Plugins/SecondScreenMap/licenses)
install(FILES LICENSE NOTICE.md DESTINATION ${LICENSES})
install(FILES extern/bcdec/LICENSE DESTINATION ${LICENSES} RENAME bcdec.txt)
install(FILES extern/CommonLibSSE-NG/EXCEPTIONS.md DESTINATION ${LICENSES} RENAME CommonLibSSE-NG-EXCEPTIONS.md)
install(DIRECTORY extern/CommonLibSSE-NG/licenses/ DESTINATION ${LICENSES}/CommonLibSSE-NG)
foreach(library directxmath directxtk fmt lz4 rapidcsv spdlog)
	install(FILES ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/${library}/copyright
		DESTINATION ${LICENSES} RENAME ${library}.txt)
endforeach()
