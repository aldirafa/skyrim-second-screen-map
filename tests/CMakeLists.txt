# Plays the part of Skyrim, using the plugin's real connection code.
# Not installed. See the "Test the map app" step in .github/workflows/build.yml.
add_executable(FakeGame FakeGame.cpp ${CMAKE_SOURCE_DIR}/plugin/src/MapApp.cpp)
target_include_directories(FakeGame PRIVATE ${CMAKE_SOURCE_DIR}/plugin/src ${CMAKE_SOURCE_DIR}/shared)
target_compile_definitions(FakeGame PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(FakeGame PRIVATE /W4 /utf-8 /permissive-)
target_link_libraries(FakeGame PRIVATE user32)

add_executable(TerrainMapTest TerrainMapTest.cpp)
target_compile_definitions(TerrainMapTest PRIVATE NOMINMAX)
target_compile_options(TerrainMapTest PRIVATE /W4 /utf-8 /permissive-)
target_link_libraries(TerrainMapTest PRIVATE TerrainMap)

add_executable(ViewControlTest ViewControlTest.cpp)
target_include_directories(ViewControlTest PRIVATE ${CMAKE_SOURCE_DIR}/app/src)
target_compile_definitions(ViewControlTest PRIVATE NOMINMAX)
target_compile_options(ViewControlTest PRIVATE /W4 /utf-8 /permissive-)
