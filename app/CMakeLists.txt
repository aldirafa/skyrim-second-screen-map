find_package(lz4 CONFIG REQUIRED)

# Reads the game's terrain textures. Separate, so tests can use it too.
add_library(TerrainMap STATIC
	src/BsaArchive.cpp
	src/DdsImage.cpp
	src/LodMesh.cpp
	src/TerrainMap.cpp)
target_include_directories(TerrainMap PUBLIC src PRIVATE ${CMAKE_SOURCE_DIR}/extern/bcdec)
target_compile_definitions(TerrainMap PRIVATE NOMINMAX)
target_compile_options(TerrainMap PRIVATE /W4 /utf-8 /permissive-)
target_link_libraries(TerrainMap PUBLIC lz4::lz4)

# The map window. A normal Windows program: it does not use CommonLibSSE-NG.
add_executable(SecondScreenMapApp WIN32
	src/main.cpp
	src/GameLink.cpp
	src/MapView.cpp
	src/MarkerLayer.cpp
	src/Monitors.cpp)

target_include_directories(SecondScreenMapApp PRIVATE ${CMAKE_SOURCE_DIR}/shared)
target_compile_definitions(SecondScreenMapApp PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(SecondScreenMapApp PRIVATE /W4 /utf-8 /permissive-)
target_link_libraries(SecondScreenMapApp PRIVATE TerrainMap d2d1 dwrite windowscodecs ole32 user32 shell32)

install(TARGETS SecondScreenMapApp RUNTIME DESTINATION SKSE/Plugins/SecondScreenMap)
install(DIRECTORY maps DESTINATION SKSE/Plugins/SecondScreenMap)
