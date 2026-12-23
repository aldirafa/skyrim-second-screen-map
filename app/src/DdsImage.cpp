#include "DdsImage.h"

#if defined(_MSC_VER)
#	pragma warning(push, 0)
#endif
#define BCDEC_IMPLEMENTATION
#include <bcdec.h>
#if defined(_MSC_VER)
#	pragma warning(pop)
#endif

#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>

namespace
{
	enum class Format
	{
		BC1,
		BC2,
		BC3,
		BC7,
		BGRA,
		RGBA
	};

	struct Header
	{
		int         width{}, height{}, mipmaps{};
		Format      format{};
		std::size_t dataOffset{};
	};

	std::uint32_t U32(const std::vector<std::uint8_t>& a_bytes, std::size_t a_offset)
	{
		std::uint32_t value;
		std::memcpy(&value, a_bytes.data() + a_offset, sizeof(value));
		return value;
	}

	constexpr std::uint32_t FourCC(const char (&a_text)[5])
	{
		return std::uint32_t(a_text[0]) | std::uint32_t(a_text[1]) << 8 | std::uint32_t(a_text[2]) << 16 | std::uint32_t(a_text[3]) << 24;
	}

	Format FormatFromDxgi(std::uint32_t a_dxgi)
	{
		switch (a_dxgi) {
		case 28: case 29: return Format::RGBA;
		case 71: case 72: return Format::BC1;
		case 74: case 75: return Format::BC2;
		case 77: case 78: return Format::BC3;
		case 87: case 88: case 91: case 93: return Format::BGRA;
		case 98: case 99: return Format::BC7;
		default: throw std::runtime_error("texture format " + std::to_string(a_dxgi) + " is not supported");
		}
	}

	Header ParseHeader(const std::vector<std::uint8_t>& a_file)
	{
		if (a_file.size() < 128 || U32(a_file, 0) != FourCC("DDS ")) {
			throw std::runtime_error("not a DDS texture");
		}
		Header header;
		header.height = static_cast<int>(U32(a_file, 12));
		header.width = static_cast<int>(U32(a_file, 16));
		header.mipmaps = static_cast<int>(std::clamp(U32(a_file, 28), 1u, 16u));
		header.dataOffset = 128;
		if (header.width < 1 || header.height < 1 || header.width > 16384 || header.height > 16384) {
			throw std::runtime_error("texture has a strange size");
		}

		const bool hasFourCC = (U32(a_file, 80) & 0x4) != 0;
		const auto fourCC = U32(a_file, 84);
		if (!hasFourCC) {
			if (U32(a_file, 88) != 32) {
				throw std::runtime_error("only 32-bit uncompressed textures are supported");
			}
			header.format = U32(a_file, 92) == 0x00FF0000 ? Format::BGRA : Format::RGBA;  // where red is stored
		} else if (fourCC == FourCC("DXT1")) {
			header.format = Format::BC1;
		} else if (fourCC == FourCC("DXT3")) {
			header.format = Format::BC2;
		} else if (fourCC == FourCC("DXT5")) {
			header.format = Format::BC3;
		} else if (fourCC == FourCC("DX10") && a_file.size() >= 148) {
			header.format = FormatFromDxgi(U32(a_file, 128));
			header.dataOffset = 148;
		} else {
			throw std::runtime_error("texture format is not supported");
		}
		return header;
	}

	bool IsBlockFormat(Format a_format)
	{
		return a_format != Format::BGRA && a_format != Format::RGBA;
	}

	std::size_t DataSize(Format a_format, int a_width, int a_height)
	{
		if (!IsBlockFormat(a_format)) {
			return std::size_t(a_width) * a_height * 4;
		}
		const std::size_t blocks = std::size_t((a_width + 3) / 4) * ((a_height + 3) / 4);
		return blocks * (a_format == Format::BC1 ? 8 : 16);
	}

	std::string Describe(const Header& a_header)
	{
		static constexpr const char* names[]{ "BC1", "BC2", "BC3", "BC7", "BGRA", "RGBA" };
		return std::to_string(a_header.width) + "x" + std::to_string(a_header.height) + " " + names[static_cast<int>(a_header.format)];
	}

	void DecodeBlocks(const std::uint8_t* a_source, DdsImage& a_image, Format a_format)
	{
		const std::size_t blockSize = a_format == Format::BC1 ? 8 : 16;
		for (int y = 0; y < a_image.height; y += 4) {
			for (int x = 0; x < a_image.width; x += 4, a_source += blockSize) {
				std::array<std::uint8_t, 64> block;  // 4x4 pixels, RGBA
				switch (a_format) {
				case Format::BC1: bcdec_bc1(a_source, block.data(), 16); break;
				case Format::BC2: bcdec_bc2(a_source, block.data(), 16); break;
				case Format::BC3: bcdec_bc3(a_source, block.data(), 16); break;
				default: bcdec_bc7(a_source, block.data(), 16); break;
				}
				const int rows = std::min(4, a_image.height - y);
				const int columns = std::min(4, a_image.width - x);
				for (int row = 0; row < rows; ++row) {
					auto* to = a_image.bgra.data() + (std::size_t(y + row) * a_image.width + x) * 4;
					std::memcpy(to, block.data() + row * 16, std::size_t(columns) * 4);
				}
			}
		}
	}
}

DdsInfo ReadDdsInfo(const std::vector<std::uint8_t>& a_file)
{
	const auto header = ParseHeader(a_file);
	return { header.width, header.height, Describe(header) };
}

DdsImage DecodeDds(const std::vector<std::uint8_t>& a_file, int a_minimumWidth)
{
	const auto header = ParseHeader(a_file);

	DdsImage    image{ header.width, header.height, {}, Describe(header) };
	std::size_t offset = header.dataOffset;
	for (int mip = 1; mip < header.mipmaps && image.width / 2 >= a_minimumWidth && image.height > 1; ++mip) {
		offset += DataSize(header.format, image.width, image.height);
		image.width /= 2;
		image.height /= 2;
	}

	const auto size = DataSize(header.format, image.width, image.height);
	if (offset > a_file.size() || size > a_file.size() - offset) {
		throw std::runtime_error("texture is cut off");
	}
	image.bgra.resize(std::size_t(image.width) * image.height * 4);
	if (IsBlockFormat(header.format)) {
		DecodeBlocks(a_file.data() + offset, image, header.format);
	} else {
		std::memcpy(image.bgra.data(), a_file.data() + offset, size);
	}

	for (std::size_t i = 0; i < image.bgra.size(); i += 4) {
		if (header.format != Format::BGRA) {
			std::swap(image.bgra[i], image.bgra[i + 2]);  // RGBA to BGRA
		}
		image.bgra[i + 3] = 255;
	}
	return image;
}
