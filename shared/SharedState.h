#pragma once

// The one thing the plugin and the map app share: a small block of memory that
// Windows shows to both programs. The plugin writes it, the app reads it.
// Both sides must be built from the same version of this file.

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

// Keys that zoom and move the map. The game has the keyboard while playing, so
// the plugin watches them and the app acts on them.
enum MapKey
{
	kZoomIn,
	kZoomOut,
	kMoveNorth,
	kMoveSouth,
	kMoveWest,
	kMoveEast,
	kFollowPlayer,
	kMapKeyCount
};

struct MapData
{
	// Last known position outdoors. Indoors these stay as they were, because
	// interiors have coordinates of their own that mean nothing on the map.
	float x{};         // east  (+) / west  (-), in game units
	float y{};         // north (+) / south (-)
	float heading{};   // degrees clockwise: 0 = north, 90 = east
	char  mapWorld[64]{};  // worldspace whose map to show; empty until the player has been outdoors

	char          place[128]{};  // where the player is now, as UTF-8
	std::uint32_t interior{};    // 1 = indoors

	// How long each key has been held since the game started. The app looks at
	// the difference, so it cannot miss a short press between two frames.
	std::uint32_t keyMilliseconds[kMapKeyCount]{};
};

enum class MarkerKind : std::uint16_t
{
	Place,
	City,
	Town,
	Cave,
	Fort,
	Ruin,
	QuestTarget,
	PlayerSet  // the marker players can put on the map themselves
};

struct MarkerData
{
	float         x{}, y{};
	MarkerKind    kind{};
	std::uint16_t discovered{};  // 0 = only heard of, 1 = has been there
	char          name[64]{};    // as UTF-8
};

struct MarkerList
{
	std::uint32_t count{};
	MarkerData    markers[1024]{};
};

// The reader must never see half of an update. The writer makes `sequence` odd
// while it is busy; the reader tries again if it was odd or changed meanwhile.
// This is called a seqlock: the game never has to wait for the map app.
template <class T>
struct Shared
{
	std::atomic<std::uint32_t> sequence;
	T                          data;

	void Write(const T& a_data)
	{
		const auto start = sequence.load(std::memory_order_relaxed);
		sequence.store(start + 1, std::memory_order_relaxed);
		std::atomic_thread_fence(std::memory_order_release);
		std::memcpy(static_cast<void*>(&data), &a_data, sizeof(data));
		sequence.store(start + 2, std::memory_order_release);
	}

	// False if the writer kept interfering. a_out may then be half updated, so
	// throw it away and use the previous data.
	bool Read(T& a_out) const
	{
		for (int attempt = 0; attempt < 100; ++attempt) {
			const auto before = sequence.load(std::memory_order_acquire);
			if (before % 2 != 0) {
				continue;
			}
			std::memcpy(static_cast<void*>(&a_out), &data, sizeof(a_out));
			std::atomic_thread_fence(std::memory_order_acquire);
			if (sequence.load(std::memory_order_relaxed) == before) {
				return true;
			}
		}
		return false;
	}
};

struct SharedState
{
	Shared<MapData>    player;   // written every frame
	Shared<MarkerList> markers;  // written when something changed
};
static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

// Copies text into a fixed-size field, cutting it off if it is too long.
template <std::size_t N>
void CopyText(char (&a_to)[N], std::string_view a_from)
{
	const auto length = a_from.size() < N - 1 ? a_from.size() : N - 1;
	std::memcpy(a_to, a_from.data(), length);
	std::memset(a_to + length, 0, N - length);
}

// Named after the game's process ID, so a leftover app can never read the wrong game.
inline std::wstring SharedStateName(unsigned long a_gameProcessId)
{
	return L"Local\\SecondScreenMap-" + std::to_wstring(a_gameProcessId);
}
