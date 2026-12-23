#include "BsaArchive.h"

#include <lz4frame.h>

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace
{
	constexpr std::uint32_t kHasFolderNames = 1u << 0;
	constexpr std::uint32_t kHasFileNames = 1u << 1;
	constexpr std::uint32_t kCompressed = 1u << 2;
	constexpr std::uint32_t kEmbeddedNames = 1u << 8;

	constexpr std::size_t   kHeaderSize = 36;
	constexpr std::size_t   kFolderRecordSize = 24;  // hash, count, padding, offset
	constexpr std::size_t   kFileRecordSize = 16;    // hash, size, offset
	constexpr std::uint32_t kFlipCompression = 1u << 30;
	constexpr std::uint32_t kSizeMask = kFlipCompression - 1;

	// Walks through a block of bytes and refuses to run past its end.
	class Cursor
	{
	public:
		explicit Cursor(const std::vector<std::uint8_t>& a_bytes, std::size_t a_position = 0) :
			_bytes(a_bytes), _position(a_position)
		{}

		const std::uint8_t* Take(std::size_t a_size)
		{
			if (_position > _bytes.size() || a_size > _bytes.size() - _position) {
				throw std::runtime_error("archive is damaged");
			}
			const auto* result = _bytes.data() + _position;
			_position += a_size;
			return result;
		}

		std::uint32_t U32()
		{
			std::uint32_t value;
			std::memcpy(&value, Take(sizeof(value)), sizeof(value));
			return value;
		}

		std::string ZeroTerminated()
		{
			std::string result;
			while (const auto c = *Take(1)) {
				result.push_back(static_cast<char>(c));
			}
			return result;
		}

	private:
		const std::vector<std::uint8_t>& _bytes;
		std::size_t                      _position;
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

	std::vector<std::uint8_t> Decompress(const std::uint8_t* a_data, std::size_t a_size, std::size_t a_unpackedSize)
	{
		if (a_unpackedSize > (std::size_t{ 1 } << 30)) {
			throw std::runtime_error("archived file is too large");
		}
		std::vector<std::uint8_t> result(a_unpackedSize);
		LZ4F_dctx*                context = nullptr;
		if (LZ4F_isError(LZ4F_createDecompressionContext(&context, LZ4F_VERSION))) {
			throw std::runtime_error("LZ4 could not start");
		}

		std::size_t read = 0, written = 0, hint = 1;
		while (hint != 0 && read < a_size) {
			std::size_t out = result.size() - written;
			std::size_t in = a_size - read;
			hint = LZ4F_decompress(context, result.data() + written, &out, a_data + read, &in, nullptr);
			if (LZ4F_isError(hint) || (in == 0 && out == 0)) {
				break;
			}
			read += in;
			written += out;
		}
		LZ4F_freeDecompressionContext(context);
		if (written != result.size()) {
			throw std::runtime_error("archived file could not be decompressed");
		}
		return result;
	}
}

BsaArchive::BsaArchive(const std::filesystem::path& a_file) :
	_stream(a_file, std::ios::binary), _length(std::filesystem::file_size(a_file))
{
	const auto header = ReadAt(0, kHeaderSize);
	Cursor     cursor(header);
	if (std::memcmp(cursor.Take(4), "BSA\0", 4) != 0 || cursor.U32() != 105 || cursor.U32() != kHeaderSize) {
		throw std::runtime_error("not a Skyrim Special Edition archive");
	}
	_flags = cursor.U32();
	_folderCount = cursor.U32();
	_fileCount = cursor.U32();
	_folderNamesLength = cursor.U32();
	_fileNamesLength = cursor.U32();
	if (!(_flags & kHasFolderNames) || !(_flags & kHasFileNames)) {
		throw std::runtime_error("archive has no file names");
	}
}

std::vector<std::uint8_t> BsaArchive::ReadAt(std::uint64_t a_offset, std::size_t a_size)
{
	if (a_offset > _length || a_size > _length - a_offset) {
		throw std::runtime_error("archive is damaged");
	}
	std::vector<std::uint8_t> result(a_size);
	_stream.clear();
	_stream.seekg(static_cast<std::streamoff>(a_offset));
	if (!_stream.read(reinterpret_cast<char*>(result.data()), static_cast<std::streamsize>(a_size))) {
		throw std::runtime_error("archive could not be read");
	}
	return result;
}

std::vector<BsaArchive::Entry> BsaArchive::List(const std::vector<std::string>& a_folders)
{
	// Layout: folder records, then per folder its name and file records, then all file names.
	const std::uint64_t folderRecords = std::uint64_t{ _folderCount } * kFolderRecordSize;
	const std::uint64_t fileRecords = std::uint64_t{ _folderNamesLength } + _folderCount + std::uint64_t{ _fileCount } * kFileRecordSize;
	const auto          table = ReadAt(kHeaderSize, static_cast<std::size_t>(folderRecords + fileRecords + _fileNamesLength));

	Cursor folders(table);
	Cursor files(table, static_cast<std::size_t>(folderRecords));
	Cursor names(table, static_cast<std::size_t>(folderRecords + fileRecords));

	std::vector<Entry> result;
	std::size_t        wantedLeft = a_folders.size();
	for (std::uint32_t folder = 0; folder < _folderCount; ++folder) {
		folders.Take(8);  // hash
		const auto count = folders.U32();
		folders.Take(12);  // padding and offset

		const std::size_t nameLength = *files.Take(1);  // includes the terminating zero
		const auto*       nameBytes = reinterpret_cast<const char*>(files.Take(nameLength));
		const bool        wanted = std::ranges::find(a_folders, Lower(std::string(nameBytes, nameLength > 0 ? nameLength - 1 : 0))) != a_folders.end();
		wantedLeft -= wanted;

		for (std::uint32_t file = 0; file < count; ++file) {
			files.Take(8);  // hash
			const auto size = files.U32();
			const auto offset = files.U32();
			auto       name = names.ZeroTerminated();
			if (wanted) {
				const bool flipped = (size & kFlipCompression) != 0;
				result.push_back({ Lower(std::move(name)), offset, size & kSizeMask, ((_flags & kCompressed) != 0) != flipped });
			}
		}
		if (wantedLeft == 0) {
			break;
		}
	}
	return result;
}

std::vector<std::uint8_t> BsaArchive::Read(const Entry& a_entry)
{
	const auto  bytes = ReadAt(a_entry.offset, a_entry.size);
	Cursor      cursor(bytes);
	std::size_t used = 0;
	if (_flags & kEmbeddedNames) {
		const std::size_t length = *cursor.Take(1);
		cursor.Take(length);
		used += 1 + length;
	}
	if (a_entry.compressed) {
		const auto unpackedSize = cursor.U32();
		used += 4;
		const auto packedSize = bytes.size() - used;
		return Decompress(cursor.Take(packedSize), packedSize, unpackedSize);
	}
	return { bytes.begin() + static_cast<std::ptrdiff_t>(used), bytes.end() };
}
