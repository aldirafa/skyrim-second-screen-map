#pragma once

#include "DdsImage.h"

#include <cstdint>
#include <vector>

// The shape of the land in one square of distant terrain, and the water in it.
// Coordinates are local to the square and start in its south-west corner. The
// square is normally 4096 units wide for every cell it covers.
struct LodMesh
{
	struct Point
	{
		float x{}, y{}, z{};
	};

	// Every three points are one triangle.
	std::vector<Point> land, water;
};

// Reads a .btr file, which is a NIF model. Throws std::runtime_error if it is
// damaged or of an unsupported kind.
LodMesh ReadLodMesh(const std::vector<std::uint8_t>& a_file);

// Tints the parts of a terrain texture where the water lies above the land.
// a_level: how many cells wide the square is. Returns the number of tinted pixels.
int DrawWater(DdsImage& a_image, const LodMesh& a_mesh, int a_level);
