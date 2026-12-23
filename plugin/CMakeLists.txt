# Generates the metadata SKSE reads (name, version, Address Library support)
# and builds SecondScreenMap.dll.
add_commonlibsse_plugin(SecondScreenMap
	NAME "SecondScreenMap"
	AUTHOR "oichidan"
	VERSION ${PROJECT_VERSION}
	USE_ADDRESS_LIBRARY
	SOURCES
		src/main.cpp
		src/MapApp.cpp
		src/MapKeys.cpp
		src/MarkerTracker.cpp
		src/PlayerTracker.cpp)

target_precompile_headers(SecondScreenMap PRIVATE src/pch.h)
set_source_files_properties(src/MapApp.cpp PROPERTIES
	SKIP_PRECOMPILE_HEADERS ON
	COMPILE_DEFINITIONS "UNICODE;_UNICODE;NOMINMAX;WIN32_LEAN_AND_MEAN")
target_include_directories(SecondScreenMap PRIVATE ${CMAKE_SOURCE_DIR}/shared)
target_compile_options(SecondScreenMap PRIVATE /W4 /utf-8)

# Same folder layout as Skyrim's Data folder, so dist/ can be installed as a mod.
install(TARGETS SecondScreenMap RUNTIME DESTINATION SKSE/Plugins)
