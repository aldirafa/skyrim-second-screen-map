// Writes a tiny made-up Data folder, builds a map from it and checks the colors.
// Usage: TerrainMapTest <empty folder>
#include "TerrainMap.h"

#include <lz4frame.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>

namespace
{
	using Bytes = std::string;

	void U16(Bytes& a_to, unsigned a_value) { a_to.append({ char(a_value), char(a_value >> 8) }); }
	void U32(Bytes& a_to, std::uint32_t a_value) { U16(a_to, a_value & 0xFFFF); U16(a_to, a_value >> 16); }
	void U64(Bytes& a_to, std::uint64_t a_value) { U32(a_to, std::uint32_t(a_value)); U32(a_to, std::uint32_t(a_value >> 32)); }

	constexpr unsigned kRed = 0xF800, kGreen = 0x07E0, kBlue = 0x001F, kWhite = 0xFFFF;  // RGB 5:6:5

	// A BC1 texture. Its northern half has one color, its southern half another.
	// Land has a black corner, because tiles of a single color count as empty.
	Bytes Dds(int a_side, unsigned a_north, unsigned a_south, bool a_land = true)
	{
		Bytes file("DDS ");
		U32(file, 124); U32(file, 0x21007); U32(file, a_side); U32(file, a_side); U32(file, 0); U32(file, 0);
		int mips = 1;
		for (int side = a_side; side > 8; side /= 2) ++mips;
		U32(file, mips);
		file.append(44, '\0');
		U32(file, 32); U32(file, 4); file += "DXT1";
		file.append(20, '\0');
		U32(file, 0x1000);
		file.append(16, '\0');
		for (int mip = 0, side = a_side; mip < mips; ++mip, side /= 2) {
			for (int block = 0; block < (side / 4) * (side / 4); ++block) {
				const auto color = block == 0 && a_land ? 0 : block < (side / 4) * (side / 4) / 2 ? a_north : a_south;
				U16(file, color); U16(file, color); U32(file, 0);
			}
		}
		return file;
	}

	// Skyrim SE archive with compressed files and embedded names, like the game's own.
	// One file has its compression flipped off.
	Bytes Bsa(const std::map<std::string, std::map<std::string, Bytes>>& a_folders, const std::string& a_uncompressed)
	{
		std::uint32_t fileCount = 0, folderNames = 0, fileNames = 0;
		for (const auto& [folder, files] : a_folders) {
			folderNames += std::uint32_t(folder.size() + 1);
			for (const auto& [name, data] : files) { ++fileCount; fileNames += std::uint32_t(name.size() + 1); }
		}
		const auto folderCount = std::uint32_t(a_folders.size());
		Bytes      out("BSA\0", 4);
		U32(out, 105); U32(out, 36); U32(out, 0x1 | 0x2 | 0x4 | 0x100);
		U32(out, folderCount); U32(out, fileCount); U32(out, folderNames); U32(out, fileNames); U32(out, 2);
		for (const auto& [folder, files] : a_folders) { U64(out, 0); U32(out, std::uint32_t(files.size())); U32(out, 0); U64(out, 0); }

		std::uint32_t offset = 36 + folderCount * 24 + folderNames + folderCount + fileCount * 16 + fileNames;
		Bytes         names, contents;
		for (const auto& [folder, files] : a_folders) {
			out += char(folder.size() + 1);
			out += folder + '\0';
			for (const auto& [name, data] : files) {
				const auto path = folder + "\\" + name;
				Bytes      item(1, char(path.size()));
				item += path;
				if (name == a_uncompressed) {
					item += data;
				} else {
					U32(item, std::uint32_t(data.size()));
					Bytes packed(LZ4F_compressFrameBound(data.size(), nullptr), '\0');
					packed.resize(LZ4F_compressFrame(packed.data(), packed.size(), data.data(), data.size(), nullptr));
					item += packed;
				}
				U64(out, 0); U32(out, std::uint32_t(item.size()) | (name == a_uncompressed ? 1u << 30 : 0u)); U32(out, offset);
				offset += std::uint32_t(item.size());
				names += name + '\0';
				contents += item;
			}
		}
		return out + names + contents;
	}

	void F32(Bytes& a_to, float a_value) { std::uint32_t bits; std::memcpy(&bits, &a_value, 4); U32(a_to, bits); }

	void Object(Bytes& a_to, float a_z, float a_scale)  // the part nodes and shapes share, moved up by a_z
	{
		U32(a_to, 0xFFFFFFFF); U32(a_to, 0); U32(a_to, 0xFFFFFFFF); U32(a_to, 14);
		F32(a_to, 0); F32(a_to, 0); F32(a_to, a_z);
		for (int i = 0; i < 9; ++i) F32(a_to, i % 4 == 0 ? 1.0f : 0.0f);
		F32(a_to, a_scale); U32(a_to, 0xFFFFFFFF);
	}

	Bytes Node(float a_z, std::initializer_list<int> a_children)
	{
		Bytes out;
		Object(out, a_z, 1);
		U32(out, std::uint32_t(a_children.size()));
		for (const int child : a_children) U32(out, child);
		U32(out, 0); U32(out, 0xFFFFFFFF); U32(out, 0);
		return out;
	}

	// A sheet over part of the square, from a_west to a_east, with a height at each end.
	Bytes Sheet(float a_scale, float a_west, float a_east, float a_westZ, float a_eastZ)
	{
		Bytes out;
		Object(out, 0, a_scale);
		for (int i = 0; i < 4; ++i) F32(out, 0);
		U32(out, 0xFFFFFFFF); U32(out, 0xFFFFFFFF); U32(out, 0xFFFFFFFF);
		U64(out, 0x4 | std::uint64_t{ 1 } << 44);  // 16 bytes per vertex, only a position
		U16(out, 2); U16(out, 4); U32(out, 4 * 16 + 2 * 6);
		for (const auto& [x, y] : { std::pair{ a_west, 0.0f }, { a_east, 0.0f }, { a_east, 4096.0f }, { a_west, 4096.0f } }) {
			F32(out, x); F32(out, y); F32(out, x == a_west ? a_westZ : a_eastZ); U32(out, 0);
		}
		for (const unsigned corner : { 0, 1, 2, 0, 2, 3 }) U16(out, corner);
		U32(out, 0);
		return out;
	}

	// A terrain LOD mesh: land that slopes down to the east, and water at height 0
	// (-100 in a node that is moved up by 100). In the game's files a_scale is the level.
	Bytes Btr(float a_scale)
	{
		const Bytes blocks[]{ Node(0, { 1, 2 }), Sheet(a_scale, 0, 4096, 500, -500), Node(100, { 3 }), Sheet(a_scale, 0, 4096, -100 / a_scale, -100 / a_scale) };
		const int   types[]{ 0, 1, 0, 1 };
		Bytes       out("Gamebryo File Format, Version 20.2.0.7\n");
		U32(out, 0x14020007); out += char(1); U32(out, 12); U32(out, 4); U32(out, 100);
		for (int i = 0; i < 3; ++i) { out += char(1); out += '\0'; }
		U16(out, 2);
		for (const std::string type : { "BSMultiBoundNode", "BSTriShape" }) { U32(out, std::uint32_t(type.size())); out += type; }
		for (const int type : types) U16(out, type);
		for (const auto& block : blocks) U32(out, std::uint32_t(block.size()));
		U32(out, 1); U32(out, 5); U32(out, 5); out += "chunk";
		U32(out, 0);
		for (const auto& block : blocks) out += block;
		U32(out, 1); U32(out, 0);
		return out;
	}

	void Save(const std::filesystem::path& a_path, const Bytes& a_bytes)
	{
		std::filesystem::create_directories(a_path.parent_path());
		std::ofstream(a_path, std::ios::binary) << a_bytes;
	}

	int failures = 0;

	void Check(bool a_ok, const char* a_what)
	{
		std::printf("%s  %s\n", a_ok ? "ok  " : "FAIL", a_what);
		failures += !a_ok;
	}

	// The color in the middle of a cell, or at a fraction of it, as "RGB" on/off digits.
	std::string At(const TerrainMap& a_map, double a_x, double a_y)
	{
		const int   scale = a_map.width / (a_map.east - a_map.west);
		const int   column = int((a_x - a_map.west) * scale), row = int((a_map.north - a_y) * scale);
		const auto* pixel = a_map.bgra.data() + (std::size_t(row) * a_map.width + column) * 4;
		return { char('0' + (pixel[2] > 127)), char('0' + (pixel[1] > 127)), char('0' + (pixel[0] > 127)) };
	}
}

int main(int a_argc, char** a_argv)
{
	if (a_argc != 2) {
		return 2;
	}
	const std::filesystem::path data = a_argv[1];
	const std::string           folder = "textures\\terrain\\tamriel";

	// Around Whiterun: cell 5, -2. The north-east tile only exists in the coarse level.
	Save(data / "Skyrim - Textures0.bsa", Bsa({ { "meshes", { { "a.nif", "x" }, { "b.nif", "y" } } },
		{ folder, {
			{ "tamriel.4.4.-4.dds", Dds(256, kRed, kGreen) },
			{ "tamriel.4.8.-4.dds", Dds(256, kBlue, kBlue) },
			{ "tamriel.4.4.0.dds", Dds(256, kGreen, kGreen) },
			{ "tamriel.4.0.-4.dds", Dds(512, kWhite, kWhite) },
			{ "tamriel.4.12.-4.dds", Dds(256, kGreen, kGreen, false) },
			{ "tamriel.4.16.-4.dds", Dds(256, kGreen, kGreen, false) },
			{ "tamriel.4.4.4.dds", Dds(256, kGreen, kGreen, false) },
			{ "tamriel.4.4.-8.dds", Dds(256, kGreen, kGreen, false) },
			{ "tamriel.4.-4.0.dds", Dds(256, kGreen, kGreen, false) },
			{ "tamriel.8.0.-8.dds", Dds(256, kGreen, kGreen) },
			{ "tamriel.8.8.0.dds", Dds(256, kRed, kRed) },
			{ "tamriel.4.4.-4_n.dds", Dds(64, kWhite, kWhite) } } },
		{ "meshes\\terrain\\tamriel", { { "tamriel.4.0.-4.btr", Btr(4) }, { "tamriel.4.4.-4.btr", "nonsense" }, { "tamriel.4.8.-4.btr", Btr(1) } } },
		{ "textures\\zzz", { { "c.dds", "z" } } } }, "tamriel.4.8.-4.dds"));
	Save(data / "A Mod.bsa", Bsa({ { folder, { { "Tamriel.4.8.-4.dds", Dds(128, kWhite, kWhite) } } },
		{ "meshes\\terrain\\tamriel", { { "tamriel.4.8.-4.btr", "older format" } } } }, ""));
	Save(data / "textures" / "terrain" / "tamriel" / "Tamriel.4.4.0.DDS", Dds(256, kBlue, kBlue));
	Save(data / "Broken.bsa", "BSA nonsense");

	const auto map = BuildTerrainMap(data, "Tamriel");
	std::printf("%s\n", map.report.c_str());
	Check(map.error.empty(), "map is built");
	if (!map.error.empty()) {
		return 1;
	}
	Check(map.west == 0 && map.east == 12 && map.south == -4 && map.north == 4, "covers the land and leaves out empty edges");
	Check(map.width == 12 * 64 && map.height == 8 * 64, "has the right size");
	Check(At(map, 5.5, -0.5) == "100", "north half of a tile is up");
	Check(At(map, 5.5, -3.5) == "010", "south half of a tile is down");
	Check(At(map, 1.0, -1.5) == "111", "larger tile is scaled down, land above the water stays as it is");
	Check(At(map, 1.9, -1.5) == "111" && At(map, 2.5, -1.5) != "111" && At(map, 3.9, -1.5) == "000", "the coast is in the right place");
	Check(At(map, 9.9, -1.5) == "111" && At(map, 11.9, -1.5) == "000", "also in a mesh without a scale, instead of one that cannot be read");
	Check(map.report.find("water: in 2 of 2 meshes") != std::string::npos && map.report.find("water: not a mesh") != std::string::npos, "a broken mesh only costs its water");
	Check(At(map, 9.5, -1.5) == "111", "a mod's archive beats the game's");
	Check(At(map, 5.5, 2.5) == "001", "a loose file beats archives");
	Check(At(map, 9.5, 2.5) == "100", "a coarse tile fills a gap");
	Check(At(map, 1.5, 2.5) == "000", "unknown land stays black");
	Check(map.report.find("level 8 256x256") != std::string::npos && map.report.find("decoded 2 x level 8") == std::string::npos, "covered coarse tiles are not read");
	Check(map.report.find("broken.bsa: skipped") != std::string::npos, "a broken archive is skipped");
	Check(!BuildTerrainMap(data, "Nowhere").error.empty(), "unknown world gives an error");
	return failures == 0 ? 0 : 1;
}
