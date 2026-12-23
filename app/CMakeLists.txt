# The map window. A normal Windows program: it does not use CommonLibSSE-NG.
add_executable(SecondScreenMapApp WIN32
	src/main.cpp
	src/GameLink.cpp
	src/MapView.cpp
	src/Monitors.cpp)

target_include_directories(SecondScreenMapApp PRIVATE ${CMAKE_SOURCE_DIR}/shared)
target_compile_definitions(SecondScreenMapApp PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(SecondScreenMapApp PRIVATE /W4 /utf-8 /permissive-)
target_link_libraries(SecondScreenMapApp PRIVATE d2d1 dwrite windowscodecs ole32 user32 shell32)

# Static runtime, so the .exe does not need the Visual C++ Redistributable.
set_target_properties(SecondScreenMapApp PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreaded)

install(TARGETS SecondScreenMapApp RUNTIME DESTINATION SKSE/Plugins/SecondScreenMap)
install(DIRECTORY maps DESTINATION SKSE/Plugins/SecondScreenMap)
