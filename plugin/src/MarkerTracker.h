#pragma once

// Sends known locations, quest targets and the player's own marker to the map app.
namespace MarkerTracker
{
	// Walled cities such as Whiterun are worldspaces of their own that borrow
	// the map of a parent (Tamriel). Returns the worldspace that owns the map.
	const RE::TESWorldSpace* FindMapWorld(const RE::TESWorldSpace* a_world);

	// Cheap to call every frame: looks once per second. a_mapWorld may be null.
	void Update(const RE::PlayerCharacter& a_player, const RE::TESWorldSpace* a_mapWorld);

	void Reset();
}
