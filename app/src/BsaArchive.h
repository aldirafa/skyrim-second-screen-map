#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

// Reads files out of a Skyrim Special Edition archive (.bsa, version 105).
// Throws std::runtime_error if the archive is damaged or of another kind.
class BsaArchive
{
public:
	struct Entry
	{
		std::string   name;  // lower case, without folder
		std::uint32_t offset{};
		std::uint32_t size{};
		bool          compressed{};
	};

	explicit BsaArchive(const std::filesystem::path& a_file);

	// Folders are lower case with backslashes, e.g. "textures\\terrain\\tamriel"
	std::vector<Entry> List(const std::vector<std::string>& a_folders);

	std::vector<std::uint8_t> Read(const Entry& a_entry);

private:
	std::vector<std::uint8_t> ReadAt(std::uint64_t a_offset, std::size_t a_size);

	std::ifstream _stream;
	std::uint64_t _length{};
	std::uint32_t _flags{};
	std::uint32_t _folderCount{};
	std::uint32_t _fileCount{};
	std::uint32_t _folderNamesLength{};
	std::uint32_t _fileNamesLength{};
};
