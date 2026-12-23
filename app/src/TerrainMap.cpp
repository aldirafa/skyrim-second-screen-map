#include "TerrainMap.h"

#include "BsaArchive.h"
#include "DdsImage.h"
#include "LodMesh.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <climits>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <tuple>

namespace
{
	constexpr int kMaxPixelsPerCell = 64;
	constexpr int kMaxPictureSide = 8192;  // keeps the picture below 256 MB of video memory

	// A square texture that covers level x level cells. x, y is its south-west cell.
	struct TileKey
	{
		int  level{}, x{}, y{};
		auto operator<=>(const TileKey&) const = default;
	};

	struct TileSource
	{
		std::filesystem::path       looseFile;  // used if archive is null
		std::shared_ptr<BsaArchive> archive;
		BsaArchive::Entry           entry;
		std::shared_ptr<TileSource> weaker;  // the file that this one replaces, if any

		std::vector<std::uint8_t> Read() const
		{
			if (archive) {
				return archive->Read(entry);
			}
			std::ifstream             stream(looseFile, std::ios::binary);
			std::vector<std::uint8_t> bytes(static_cast<std::size_t>(std::filesystem::file_size(looseFile)));
			if (!stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
				throw std::runtime_error("file could not be read");
			}
			return bytes;
		}
	};

	using Tiles = std::map<TileKey, TileSource>;

	struct TerrainFiles
	{
		Tiles textures;
		Tiles meshes;  // needed for the water
	};

	std::string Lower(std::string a_text)
	{
		for (auto& c : a_text) {
			if (c >= 'A' && c <= 'Z') {
				c = static_cast<char>(c - 'A' + 'a');
			}
		}
		return a_text;
	}

	std::string FileName(const std::filesystem::path& a_path)
	{
		const auto name = a_path.filename().u8string();
		return Lower(std::string(name.begin(), name.end()));
	}

	// "tamriel.4.-12.8.dds" to { 4, -12, 8 }. Normal maps ("..._n.dds") do not match.
	std::optional<TileKey> ParseTileName(std::string_view a_name, std::string_view a_world, std::string_view a_extension)
	{
		if (!a_name.starts_with(a_world) || !a_name.ends_with(a_extension)) {
			return std::nullopt;
		}
		a_name.remove_prefix(a_world.size());
		a_name.remove_suffix(a_extension.size());

		int         numbers[3]{};
		const char* at = a_name.data();
		const char* end = at + a_name.size();
		for (int& number : numbers) {
			if (at == end || *at != '.') {
				return std::nullopt;
			}
			const auto [next, error] = std::from_chars(at + 1, end, number);
			if (error != std::errc{} || number < -4096 || number > 4096) {
				return std::nullopt;
			}
			at = next;
		}
		const int level = numbers[0];
		if (at != end || (level != 4 && level != 8 && level != 16 && level != 32)) {
			return std::nullopt;
		}
		return TileKey{ level, numbers[1], numbers[2] };
	}

	void Replace(Tiles& a_tiles, const TileKey& a_key, TileSource a_source)
	{
		auto& current = a_tiles[a_key];
		if (current.archive || !current.looseFile.empty()) {
			a_source.weaker = std::make_shared<TileSource>(std::move(current));
		}
		current = std::move(a_source);
	}

	// Some mods come with meshes in the format of the older Skyrim. The mesh they
	// replace still shows nearly the same water.
	LodMesh ReadAnyMesh(const TileSource& a_source)
	{
		try {
			return ReadLodMesh(a_source.Read());
		} catch (const std::exception&) {
			if (!a_source.weaker) {
				throw;
			}
			return ReadAnyMesh(*a_source.weaker);
		}
	}

	// Later finds replace earlier ones, so go from weakest to strongest, like the
	// game: its own archives, archives of mods, loose files. (Between mods the
	// real order is the load order, which is not known here.)
	TerrainFiles FindTiles(const std::filesystem::path& a_data, const std::string& a_world, std::string& a_report, std::stop_token a_stop)
	{
		std::vector<std::filesystem::path> archives;
		for (const auto& file : std::filesystem::directory_iterator(a_data)) {
			if (FileName(file.path()).ends_with(".bsa")) {
				archives.push_back(file.path());
			}
		}
		std::ranges::sort(archives, {}, [](const auto& a_path) {
			const auto name = FileName(a_path);
			return std::pair(!name.starts_with("skyrim - "), name);
		});
		a_report += "archives in Data: " + std::to_string(archives.size()) + "\n";

		TerrainFiles files;
		const std::vector<std::string> folders{ "textures\\terrain\\" + a_world, "meshes\\terrain\\" + a_world };
		for (const auto& path : archives) {
			if (a_stop.stop_requested()) {
				return {};
			}
			try {
				const auto archive = std::make_shared<BsaArchive>(path);
				int        textures = 0, meshes = 0;
				for (auto& entry : archive->List(folders)) {
					if (const auto texture = ParseTileName(entry.name, a_world, ".dds")) {
						files.textures[*texture] = { {}, archive, std::move(entry) };
						++textures;
					} else if (const auto mesh = ParseTileName(entry.name, a_world, ".btr")) {
						Replace(files.meshes, *mesh, { {}, archive, std::move(entry) });
						++meshes;
					}
				}
				if (textures + meshes > 0) {
					a_report += "  " + FileName(path) + ": " + std::to_string(textures) + " tiles, " + std::to_string(meshes) + " meshes\n";
				}
			} catch (const std::exception& error) {
				a_report += "  " + FileName(path) + ": skipped, " + error.what() + "\n";
			}
		}

		const auto addLoose = [&](const char* a_kind, std::string_view a_extension, Tiles& a_to) {
			int             count = 0;
			std::error_code ignored;
			for (const auto& file : std::filesystem::directory_iterator(a_data / a_kind / "terrain" / a_world, ignored)) {
				if (const auto key = ParseTileName(FileName(file.path()), a_world, a_extension)) {
					Replace(a_to, *key, { file.path(), nullptr, {} });
					++count;
				}
			}
			return std::to_string(count);
		};
		a_report += "loose tiles: " + addLoose("textures", ".dds", files.textures);
		a_report += ", loose meshes: " + addLoose("meshes", ".btr", files.meshes) + "\n";
		return files;
	}

	// True for tiles without any land: the game fills those with a single color.
	bool IsEmpty(const TileSource& a_tile)
	{
		try {
			const auto image = DecodeDds(a_tile.Read(), 64);
			for (int channel = 0; channel < 3; ++channel) {
				int low = 255, high = 0;
				for (std::size_t i = channel; i < image.bgra.size(); i += 4) {
					low = std::min<int>(low, image.bgra[i]);
					high = std::max<int>(high, image.bgra[i]);
				}
				if (high - low > 8) {
					return false;
				}
			}
			return true;
		} catch (const std::exception&) {
			return false;  // the reason is reported while painting
		}
	}

	// Worldspaces are surrounded by a wide band of nothing. Leaving that out
	// makes room for a sharper picture. Moves each edge inwards until it meets land.
	void CropEmptyEdges(TerrainMap& a_map, const Tiles& a_tiles, int a_level)
	{
		std::map<TileKey, bool> known;  // corners belong to two edges
		const auto              edgeIsEmpty = [&](int a_west, int a_east, int a_south, int a_north) {
			for (auto tile = a_tiles.begin(); tile != a_tiles.end() && tile->first.level == a_level; ++tile) {
				const auto& key = tile->first;
				if (key.x < a_west || key.x >= a_east || key.y < a_south || key.y >= a_north) {
					continue;
				}
				const auto [entry, isNew] = known.try_emplace(key, false);
				if (isNew) {
					entry->second = IsEmpty(tile->second);
				}
				if (!entry->second) {
					return false;
				}
			}
			return true;
		};

		const auto full = std::tuple(a_map.west, a_map.east, a_map.south, a_map.north);
		int &west = a_map.west, &east = a_map.east, &south = a_map.south, &north = a_map.north;
		while (west < east && edgeIsEmpty(west, west + a_level, south, north)) west += a_level;
		while (west < east && edgeIsEmpty(east - a_level, east, south, north)) east -= a_level;
		while (south < north && edgeIsEmpty(west, east, south, south + a_level)) south += a_level;
		while (south < north && edgeIsEmpty(west, east, north - a_level, north)) north -= a_level;
		if (west >= east || south >= north) {
			std::tie(a_map.west, a_map.east, a_map.south, a_map.north) = full;  // nothing but empty tiles
		}
	}

	// Copies a tile into the picture, resized to a_side x a_side pixels.
	// Pixels that already have a color (alpha is not 0) are kept.
	void Paint(TerrainMap& a_map, const DdsImage& a_tile, int a_left, int a_top, int a_side)
	{
		for (int y = std::max(0, -a_top); y < std::min(a_side, a_map.height - a_top); ++y) {
			const int fromY = static_cast<int>(std::int64_t{ y } * a_tile.height / a_side);
			const int toY = std::max(fromY + 1, static_cast<int>(std::int64_t{ y + 1 } * a_tile.height / a_side));
			for (int x = std::max(0, -a_left); x < std::min(a_side, a_map.width - a_left); ++x) {
				auto* to = a_map.bgra.data() + (std::size_t(a_top + y) * a_map.width + a_left + x) * 4;
				if (to[3] != 0) {
					continue;
				}
				const int fromX = static_cast<int>(std::int64_t{ x } * a_tile.width / a_side);
				const int toX = std::max(fromX + 1, static_cast<int>(std::int64_t{ x + 1 } * a_tile.width / a_side));

				// Average of all source pixels that land on this one.
				unsigned sum[3]{};
				for (int sy = fromY; sy < toY; ++sy) {
					for (int sx = fromX; sx < toX; ++sx) {
						const auto* from = a_tile.bgra.data() + (std::size_t(sy) * a_tile.width + sx) * 4;
						sum[0] += from[0];
						sum[1] += from[1];
						sum[2] += from[2];
					}
				}
				const auto count = static_cast<unsigned>((toY - fromY) * (toX - fromX));
				to[0] = static_cast<std::uint8_t>(sum[0] / count);
				to[1] = static_cast<std::uint8_t>(sum[1] / count);
				to[2] = static_cast<std::uint8_t>(sum[2] / count);
				to[3] = 255;
			}
		}
	}

	// True if every cell in this part of the picture has been painted.
	bool IsPainted(const TerrainMap& a_map, int a_left, int a_top, int a_side, int a_pixelsPerCell)
	{
		for (int y = std::max(0, a_top); y < std::min(a_top + a_side, a_map.height); y += a_pixelsPerCell) {
			for (int x = std::max(0, a_left); x < std::min(a_left + a_side, a_map.width); x += a_pixelsPerCell) {
				if (a_map.bgra[(std::size_t(y) * a_map.width + x) * 4 + 3] == 0) {
					return false;
				}
			}
		}
		return true;
	}

	void Build(TerrainMap& a_map, const std::filesystem::path& a_data, const std::string& a_world, std::stop_token a_stop)
	{
		const auto [tiles, meshes] = FindTiles(a_data, a_world, a_map.report, a_stop);
		if (a_stop.stop_requested()) {
			return;
		}
		if (tiles.empty()) {
			a_map.error = "the game has no distant terrain for " + a_world;
			return;
		}

		// The map is sorted by level first, so it starts with the most detailed one.
		const int finest = tiles.begin()->first.level;
		a_map.west = a_map.south = INT_MAX;
		a_map.east = a_map.north = INT_MIN;
		std::map<int, int> perLevel;
		int                pixelsPerCell = 0;
		for (const auto& [key, source] : tiles) {
			++perLevel[key.level];
			if (key.level != finest) {
				continue;
			}
			a_map.west = std::min(a_map.west, key.x);
			a_map.south = std::min(a_map.south, key.y);
			a_map.east = std::max(a_map.east, key.x + key.level);
			a_map.north = std::max(a_map.north, key.y + key.level);
			if (pixelsPerCell == 0) {
				try {
					pixelsPerCell = std::clamp(ReadDdsInfo(source.Read()).width / finest, 1, kMaxPixelsPerCell);
				} catch (const std::exception&) {
					// The next tile may be fine; errors are reported while painting.
				}
			}
		}
		for (const auto& [level, count] : perLevel) {
			a_map.report += "level " + std::to_string(level) + ": " + std::to_string(count) + " tiles\n";
		}

		CropEmptyEdges(a_map, tiles, finest);

		const int longestSide = std::max(a_map.east - a_map.west, a_map.north - a_map.south);
		pixelsPerCell = std::max(1, std::min(pixelsPerCell, kMaxPictureSide / longestSide));
		if (longestSide * pixelsPerCell > kMaxPictureSide) {
			a_map.error = a_world + " is too large";
			return;
		}
		a_map.width = (a_map.east - a_map.west) * pixelsPerCell;
		a_map.height = (a_map.north - a_map.south) * pixelsPerCell;
		a_map.bgra.assign(std::size_t(a_map.width) * a_map.height * 4, 0);

		// Detailed tiles first. Coarse ones only fill what is still missing, so
		// most of them do not have to be read at all.
		std::map<std::string, int> formats, failures;
		int                        painted = 0, withWater = 0, meshesRead = 0;
		for (const auto& [key, source] : tiles) {
			if (a_stop.stop_requested()) {
				return;
			}
			const int side = key.level * pixelsPerCell;
			const int left = (key.x - a_map.west) * pixelsPerCell;
			const int top = (a_map.north - key.y - key.level) * pixelsPerCell;
			if (IsPainted(a_map, left, top, side, pixelsPerCell)) {
				continue;  // also true for tiles outside the picture
			}
			try {
				auto image = DecodeDds(source.Read(), side);
				if (const auto mesh = meshes.find(key); mesh != meshes.end()) {
					try {
						withWater += DrawWater(image, ReadAnyMesh(mesh->second), key.level) > 0;
						++meshesRead;
					} catch (const std::exception& error) {
						++failures[std::string("water: ") + error.what()];  // the land is still fine
					}
				}
				Paint(a_map, image, left, top, side);
				++formats["level " + std::to_string(key.level) + " " + image.format];
				++painted;
			} catch (const std::exception& error) {
				++failures[error.what()];
			}
		}
		for (std::size_t i = 3; i < a_map.bgra.size(); i += 4) {
			a_map.bgra[i] = 255;
		}
		for (const auto& [format, count] : formats) {
			a_map.report += "decoded " + std::to_string(count) + " x " + format + "\n";
		}
		for (const auto& [reason, count] : failures) {
			a_map.report += "FAILED " + std::to_string(count) + " x " + reason + "\n";
		}
		a_map.report += "water: in " + std::to_string(withWater) + " of " + std::to_string(meshesRead) + " meshes\n";
		if (painted == 0) {
			a_map.error = "terrain textures could not be read: " + failures.begin()->first;
		}
		a_map.report += "cells: west " + std::to_string(a_map.west) + ", east " + std::to_string(a_map.east) +
		                ", south " + std::to_string(a_map.south) + ", north " + std::to_string(a_map.north) + "\n" +
		                "picture: " + std::to_string(a_map.width) + "x" + std::to_string(a_map.height) + " px, " +
		                std::to_string(pixelsPerCell) + " px per cell\n";
	}
}

TerrainMap BuildTerrainMap(const std::filesystem::path& a_dataFolder, const std::string& a_world, std::stop_token a_stop)
{
	const auto start = std::chrono::steady_clock::now();
	TerrainMap map;
	try {
		Build(map, a_dataFolder, Lower(a_world), a_stop);
	} catch (const std::exception& error) {
		map.error = error.what();
	}
	const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
	map.report += "took " + std::to_string(elapsed.count()) + " ms\n";
	return map;
}
