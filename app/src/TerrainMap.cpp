#include "TerrainMap.h"

#include "BsaArchive.h"
#include "DdsImage.h"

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
	std::optional<TileKey> ParseTileName(std::string_view a_name, std::string_view a_world)
	{
		if (!a_name.starts_with(a_world) || !a_name.ends_with(".dds")) {
			return std::nullopt;
		}
		a_name.remove_prefix(a_world.size());
		a_name.remove_suffix(4);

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

	// Later finds replace earlier ones, so go from weakest to strongest, like the
	// game: its own archives, archives of mods, loose files. (Between mods the
	// real order is the load order, which is not known here.)
	Tiles FindTiles(const std::filesystem::path& a_data, const std::string& a_world, std::string& a_report, std::stop_token a_stop)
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

		Tiles      tiles;
		const auto folder = "textures\\terrain\\" + a_world;
		for (const auto& path : archives) {
			if (a_stop.stop_requested()) {
				return {};
			}
			try {
				const auto archive = std::make_shared<BsaArchive>(path);
				int        found = 0;
				for (auto& entry : archive->List(folder)) {
					if (const auto key = ParseTileName(entry.name, a_world)) {
						tiles[*key] = { {}, archive, std::move(entry) };
						++found;
					}
				}
				if (found > 0) {
					a_report += "  " + FileName(path) + ": " + std::to_string(found) + " tiles\n";
				}
			} catch (const std::exception& error) {
				a_report += "  " + FileName(path) + ": skipped, " + error.what() + "\n";
			}
		}

		int             loose = 0;
		std::error_code ignored;
		for (const auto& file : std::filesystem::directory_iterator(a_data / "textures" / "terrain" / a_world, ignored)) {
			if (const auto key = ParseTileName(FileName(file.path()), a_world)) {
				tiles[*key] = { file.path(), nullptr, {} };
				++loose;
			}
		}
		a_report += "loose tiles: " + std::to_string(loose) + "\n";
		return tiles;
	}

	// Copies a tile into the picture, resized to a_side x a_side pixels.
	void Paint(TerrainMap& a_map, const DdsImage& a_tile, int a_left, int a_top, int a_side)
	{
		for (int y = std::max(0, -a_top); y < std::min(a_side, a_map.height - a_top); ++y) {
			const int fromY = static_cast<int>(std::int64_t{ y } * a_tile.height / a_side);
			const int toY = std::max(fromY + 1, static_cast<int>(std::int64_t{ y + 1 } * a_tile.height / a_side));
			for (int x = std::max(0, -a_left); x < std::min(a_side, a_map.width - a_left); ++x) {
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
				auto*      to = a_map.bgra.data() + (std::size_t(a_top + y) * a_map.width + a_left + x) * 4;
				to[0] = static_cast<std::uint8_t>(sum[0] / count);
				to[1] = static_cast<std::uint8_t>(sum[1] / count);
				to[2] = static_cast<std::uint8_t>(sum[2] / count);
			}
		}
	}

	void Build(TerrainMap& a_map, const std::filesystem::path& a_data, const std::string& a_world, std::stop_token a_stop)
	{
		const auto tiles = FindTiles(a_data, a_world, a_map.report, a_stop);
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

		const int longestSide = std::max(a_map.east - a_map.west, a_map.north - a_map.south);
		pixelsPerCell = std::max(pixelsPerCell, 1);
		while (pixelsPerCell > 1 && longestSide * pixelsPerCell > kMaxPictureSide) {
			pixelsPerCell /= 2;
		}
		if (longestSide * pixelsPerCell > kMaxPictureSide) {
			a_map.error = a_world + " is too large";
			return;
		}
		a_map.width = (a_map.east - a_map.west) * pixelsPerCell;
		a_map.height = (a_map.north - a_map.south) * pixelsPerCell;
		a_map.bgra.assign(std::size_t(a_map.width) * a_map.height * 4, 0);
		for (std::size_t i = 3; i < a_map.bgra.size(); i += 4) {
			a_map.bgra[i] = 255;
		}

		// Coarse tiles first; detailed ones then cover them wherever they exist.
		std::map<std::string, int> formats, failures;
		int                        painted = 0;
		for (auto tile = tiles.rbegin(); tile != tiles.rend(); ++tile) {
			if (a_stop.stop_requested()) {
				return;
			}
			const auto& [key, source] = *tile;
			try {
				const int  side = key.level * pixelsPerCell;
				const auto image = DecodeDds(source.Read(), side);
				Paint(a_map, image, (key.x - a_map.west) * pixelsPerCell, (a_map.north - key.y - key.level) * pixelsPerCell, side);
				++formats["level " + std::to_string(key.level) + " " + image.format];
				++painted;
			} catch (const std::exception& error) {
				++failures[error.what()];
			}
		}
		for (const auto& [format, count] : formats) {
			a_map.report += "decoded " + std::to_string(count) + " x " + format + "\n";
		}
		for (const auto& [reason, count] : failures) {
			a_map.report += "FAILED " + std::to_string(count) + " x " + reason + "\n";
		}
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
