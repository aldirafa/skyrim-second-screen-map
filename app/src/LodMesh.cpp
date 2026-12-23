#include "LodMesh.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>

// File layout: https://github.com/niftools/nifxml
// What is where in a terrain LOD file: the first child of the root is the land,
// the second is a node that holds the water surfaces.

namespace
{
	constexpr float kCellSize = 4096.0f;  // game units

	class Reader
	{
	public:
		Reader(const std::uint8_t* a_begin, std::size_t a_size) :
			_at(a_begin), _left(a_size)
		{}

		const std::uint8_t* Skip(std::size_t a_size)
		{
			if (a_size > _left) {
				throw std::runtime_error("mesh is damaged");
			}
			const auto* result = _at;
			_at += a_size;
			_left -= a_size;
			return result;
		}

		template <class T>
		T Get()
		{
			T value;
			std::memcpy(&value, Skip(sizeof(T)), sizeof(T));
			return value;
		}

		std::string Text(std::size_t a_length)
		{
			const auto* text = reinterpret_cast<const char*>(Skip(a_length));
			return { text, a_length };
		}

	private:
		const std::uint8_t* _at;
		std::size_t         _left;
	};

	struct Transform
	{
		std::array<float, 3> move{};
		std::array<float, 9> rotation{ 1, 0, 0, 0, 1, 0, 0, 0, 1 };
		float                scale = 1;

		LodMesh::Point operator()(const LodMesh::Point& a_point) const
		{
			const auto row = [&](int a_row) {
				const auto* r = rotation.data() + a_row * 3;
				return move[a_row] + scale * (r[0] * a_point.x + r[1] * a_point.y + r[2] * a_point.z);
			};
			return { row(0), row(1), row(2) };
		}
	};

	class NifFile
	{
	public:
		explicit NifFile(const std::vector<std::uint8_t>& a_file)
		{
			Reader reader(a_file.data(), a_file.size());
			if (a_file.size() < 20 || reader.Text(20) != "Gamebryo File Format") {
				throw std::runtime_error("not a mesh");
			}
			while (reader.Get<char>() != '\n') {}
			if (reader.Get<std::uint32_t>() != 0x14020007) {
				throw std::runtime_error("unsupported mesh version");
			}
			reader.Skip(1 + 4);  // byte order, user version
			const auto blockCount = reader.Get<std::uint32_t>();
			if (reader.Get<std::uint32_t>() != 100) {
				throw std::runtime_error("mesh is not made for Skyrim Special Edition");
			}
			for (int i = 0; i < 3; ++i) {
				reader.Skip(reader.Get<std::uint8_t>());  // author and export scripts
			}

			std::vector<std::string> types(reader.Get<std::uint16_t>());
			for (auto& type : types) {
				type = reader.Text(reader.Get<std::uint32_t>());
			}
			Reader typeIndices(reader.Skip(std::size_t{ blockCount } * 2), std::size_t{ blockCount } * 2);
			Reader sizes(reader.Skip(std::size_t{ blockCount } * 4), std::size_t{ blockCount } * 4);
			const auto stringCount = reader.Get<std::uint32_t>();
			reader.Skip(4);  // longest string
			for (std::uint32_t i = 0; i < stringCount; ++i) {
				reader.Skip(reader.Get<std::uint32_t>());
			}
			reader.Skip(std::size_t{ reader.Get<std::uint32_t>() } * 4);  // groups

			for (std::uint32_t i = 0; i < blockCount; ++i) {
				const std::size_t type = typeIndices.Get<std::uint16_t>() & 0x7FFF;
				const auto        size = sizes.Get<std::uint32_t>();
				if (type >= types.size()) {
					throw std::runtime_error("mesh is damaged");
				}
				_blocks.push_back({ types[type], reader.Skip(size), size });
			}
		}

		// The blocks a node holds. Empty for anything that is not a node.
		std::vector<std::int32_t> Children(std::int32_t a_block) const
		{
			if (!IsNode(a_block)) {
				return {};
			}
			auto reader = Open(a_block);
			ReadObject(reader);
			const auto                count = reader.Get<std::uint32_t>();
			Reader                    list(reader.Skip(std::size_t{ count } * 4), std::size_t{ count } * 4);
			std::vector<std::int32_t> result(count);
			for (auto& child : result) {
				child = list.Get<std::int32_t>();
			}
			return result;
		}

		bool IsNode(std::int32_t a_block) const { return Type(a_block).ends_with("Node"); }
		bool IsShape(std::int32_t a_block) const { return Type(a_block) == "BSTriShape" || Type(a_block) == "BSSubIndexTriShape"; }

		Transform Placement(std::int32_t a_block) const
		{
			auto reader = Open(a_block);
			return ReadObject(reader);
		}

		void AddTriangles(std::int32_t a_block, const Transform* a_parent, std::vector<LodMesh::Point>& a_to) const
		{
			auto       reader = Open(a_block);
			const auto transform = ReadObject(reader);
			reader.Skip(16 + 3 * 4);  // bounding sphere; skin, shader and alpha
			const auto        description = reader.Get<std::uint64_t>();
			const std::size_t triangleCount = reader.Get<std::uint16_t>();
			const std::size_t vertexCount = reader.Get<std::uint16_t>();
			const std::size_t vertexSize = (description & 0xF) * 4;
			if (reader.Get<std::uint32_t>() == 0) {
				return;
			}
			if (!(description >> 44 & 1) || vertexSize < 12) {
				throw std::runtime_error("mesh has no positions");
			}

			std::vector<LodMesh::Point> points(vertexCount);
			for (auto& point : points) {
				Reader vertex(reader.Skip(vertexSize), vertexSize);
				point = { vertex.Get<float>(), vertex.Get<float>(), vertex.Get<float>() };
				if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) {
					throw std::runtime_error("mesh is damaged");
				}
				point = transform(point);
				if (a_parent) {
					point = (*a_parent)(point);
				}
			}
			for (std::size_t i = 0; i < triangleCount * 3; ++i) {
				const auto index = reader.Get<std::uint16_t>();
				if (index >= points.size()) {
					throw std::runtime_error("mesh is damaged");
				}
				a_to.push_back(points[index]);
			}
		}

	private:
		struct Block
		{
			std::string         type;
			const std::uint8_t* data{};
			std::size_t         size{};
		};

		std::string Type(std::int32_t a_block) const
		{
			return a_block >= 0 && std::size_t(a_block) < _blocks.size() ? _blocks[a_block].type : std::string();
		}

		Reader Open(std::int32_t a_block) const { return { _blocks[a_block].data, _blocks[a_block].size }; }

		// The part that nodes and shapes have in common.
		static Transform ReadObject(Reader& a_reader)
		{
			a_reader.Skip(4);                                                 // name
			a_reader.Skip(std::size_t{ a_reader.Get<std::uint32_t>() } * 4);  // extra data
			a_reader.Skip(4 + 4);                                             // controller, flags
			Transform result;
			result.move = a_reader.Get<decltype(result.move)>();
			result.rotation = a_reader.Get<decltype(result.rotation)>();
			result.scale = a_reader.Get<float>();
			a_reader.Skip(4);  // collision
			return result;
		}

		std::vector<Block> _blocks;
	};

	// The highest surface above every pixel, or "nothing" where there is none.
	constexpr float kNothing = std::numeric_limits<float>::lowest();

	std::vector<float> Heights(const std::vector<LodMesh::Point>& a_triangles, float a_side, int a_width, int a_height)
	{
		std::vector<float> result(std::size_t(a_width) * a_height, kNothing);
		const auto         toImage = [&](const LodMesh::Point& a_point) {
			// North is up, but rows count downwards. Pixels are sampled in their middle.
			return LodMesh::Point{ a_point.x / a_side * a_width - 0.5f, (1 - a_point.y / a_side) * a_height - 0.5f, a_point.z };
		};
		for (std::size_t i = 0; i + 2 < a_triangles.size(); i += 3) {
			const auto  a = toImage(a_triangles[i]), b = toImage(a_triangles[i + 1]), c = toImage(a_triangles[i + 2]);
			const float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
			if (std::abs(area) < 1e-6f) {
				continue;  // seen from its side, like the skirts around each square
			}
			const auto first = [](float a_value, int a_limit) { return int(std::ceil(std::clamp(a_value, 0.0f, float(a_limit)))); };
			const auto last = [](float a_value, int a_limit) { return int(std::floor(std::clamp(a_value, -1.0f, float(a_limit - 1)))); };
			const auto [minX, maxX] = std::minmax({ a.x, b.x, c.x });
			const auto [minY, maxY] = std::minmax({ a.y, b.y, c.y });
			for (int y = first(minY, a_height); y <= last(maxY, a_height); ++y) {
				for (int x = first(minX, a_width); x <= last(maxX, a_width); ++x) {
					const float toB = ((x - a.x) * (c.y - a.y) - (c.x - a.x) * (y - a.y)) / area;
					const float toC = ((b.x - a.x) * (y - a.y) - (x - a.x) * (b.y - a.y)) / area;
					if (toB >= -1e-4f && toC >= -1e-4f && toB + toC <= 1 + 1e-4f) {
						auto& height = result[std::size_t(y) * a_width + x];
						height = std::max(height, a.z + toB * (b.z - a.z) + toC * (c.z - a.z));
					}
				}
			}
		}
		return result;
	}
}

LodMesh ReadLodMesh(const std::vector<std::uint8_t>& a_file)
{
	const NifFile file(a_file);
	const auto    parts = file.Children(0);
	LodMesh       mesh;
	if (!parts.empty() && file.IsShape(parts[0])) {
		file.AddTriangles(parts[0], nullptr, mesh.land);
	}
	if (mesh.land.empty()) {
		throw std::runtime_error("mesh has no land");
	}
	for (std::size_t i = 1; i < parts.size(); ++i) {
		if (!file.IsNode(parts[i])) {
			continue;
		}
		const auto placement = file.Placement(parts[i]);
		for (const auto surface : file.Children(parts[i])) {
			if (file.IsShape(surface)) {
				file.AddTriangles(surface, &placement, mesh.water);
			}
		}
	}
	return mesh;
}

int DrawWater(DdsImage& a_image, const LodMesh& a_mesh, int a_level)
{
	if (a_mesh.water.empty()) {
		return 0;
	}
	// Vertices run from 0 to 4096 whatever the level. Normally the shapes then have
	// the level as their scale, which was applied while reading.
	float extent = 0;
	for (const auto& point : a_mesh.land) {
		extent = std::max({ extent, point.x, point.y });
	}
	const float side = extent > kCellSize * 1.01f ? kCellSize * float(a_level) : kCellSize;
	const float toGameUnits = kCellSize * float(a_level) / side;

	const auto land = Heights(a_mesh.land, side, a_image.width, a_image.height);
	const auto water = Heights(a_mesh.water, side, a_image.width, a_image.height);

	constexpr float shallow[]{ 0x8C, 0x74, 0x4A }, deep[]{ 0x5E, 0x43, 0x24 };  // blue, green, red
	constexpr float kDeep = 1000;                                               // game units
	int             tinted = 0;
	for (std::size_t i = 0; i < water.size(); ++i) {
		if (water[i] <= land[i]) {
			continue;
		}
		const float depth = land[i] == kNothing ? 1.0f : std::min((water[i] - land[i]) * toGameUnits / kDeep, 1.0f);
		const float strength = 0.6f + 0.35f * depth;
		for (int channel = 0; channel < 3; ++channel) {
			auto&       value = a_image.bgra[i * 4 + channel];
			const float color = shallow[channel] + (deep[channel] - shallow[channel]) * depth;
			value = static_cast<std::uint8_t>(std::lround(float(value) + (color - float(value)) * strength));
		}
		++tinted;
	}
	return tinted;
}
