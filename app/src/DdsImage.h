#pragma once

#include <cstdint>
#include <string>
#include <vector>

// One picture out of a .dds texture file.
struct DdsImage
{
	int                       width{}, height{};
	std::vector<std::uint8_t> bgra;
	std::string               format;  // e.g. "512x512 BC1", describes the whole file
};

struct DdsInfo
{
	int         width{}, height{};
	std::string format;
};

// Both throw std::runtime_error if the texture is damaged or of an unsupported kind.
DdsInfo ReadDdsInfo(const std::vector<std::uint8_t>& a_file);

// Textures hold smaller copies of themselves (mipmaps). This decodes the
// smallest one that is still at least a_minimumWidth wide.
DdsImage DecodeDds(const std::vector<std::uint8_t>& a_file, int a_minimumWidth);
