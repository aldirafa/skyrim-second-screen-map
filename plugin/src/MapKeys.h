#pragma once

struct MapData;

// Watches the keys that zoom and move the map while the player is in the game.
namespace MapKeys
{
	// Call once, after kDataLoaded.
	void Install();

	// Copies how long each key has been held so far.
	void Store(MapData& a_data);
}
