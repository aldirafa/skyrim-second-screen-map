# Generates the metadata SKSE reads (name, version, Address Library support)
# and builds SecondScreenMap.dll.
add_commonlibsse_plugin(SecondScreenMap
	NAME "SecondScreenMap"
	AUTHOR "aldirafa"
	VERSION ${PROJECT_VERSION}
	USE_ADDRESS_LIBRARY
	SOURCES
		src/main.cpp
		src/PlayerTracker.cpp)

target_precompile_headers(SecondScreenMap PRIVATE src/pch.h)
target_compile_options(SecondScreenMap PRIVATE /W4 /utf-8)

# Same folder layout as Skyrim's Data folder, so dist/ can be installed as a mod.
install(TARGETS SecondScreenMap RUNTIME DESTINATION SKSE/Plugins)
