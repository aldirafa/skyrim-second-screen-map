#pragma once

#include <filesystem>
#include <string>

struct MapData;
struct MarkerList;

// The plugin's end of the connection to the map app.
// Functions that can fail return a Windows error code; 0 means success.
namespace MapApp
{
	bool HasSecondMonitor();

	// Creates the shared memory. Call before the others.
	unsigned long Connect();

	// Starts the app. It closes by itself when this process ends.
	unsigned long Launch(const std::filesystem::path& a_exe, const std::wstring& a_extraArguments = {});

	void Publish(const MapData& a_data);
	void Publish(const MarkerList& a_markers);

	// Skyrim's Data folder, and the app inside it.
	std::filesystem::path DataFolder();
	std::filesystem::path DefaultPath();
}
