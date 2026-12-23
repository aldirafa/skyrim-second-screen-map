#pragma once

#include <cstdint>
#include <filesystem>
#include <stop_token>
#include <string>
#include <vector>

// A picture of a worldspace seen from above, put together from the textures the
// game uses for distant land (LOD). Rows run from north to south.
struct TerrainMap
{
	// The area the picture covers, in cells.
	int west{}, east{}, south{}, north{};

	int                       width{}, height{};
	std::vector<std::uint8_t> bgra;

	std::string error;   // empty = success
	std::string report;  // what was found, for troubleshooting
};

// Looks for textures\terrain\<world>\<world>.<level>.<x>.<y>.dds, both as loose
// files and inside .bsa archives. Takes seconds, so run it on another thread.
TerrainMap BuildTerrainMap(const std::filesystem::path& a_dataFolder, const std::string& a_world, std::stop_token a_stop = {});
