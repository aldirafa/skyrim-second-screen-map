#include "PlayerTracker.h"

#include "MapApp.h"
#include "MapKeys.h"
#include "MarkerTracker.h"
#include "SharedState.h"

namespace
{
	MapData                  current;
	const RE::TESWorldSpace* mapWorld = nullptr;  // the one current.mapWorld names

	// Fills in what changed. Returns false if there is nothing useful to read.
	bool ReadPlayer(const RE::PlayerCharacter& a_player, MapData& a_data)
	{
		const auto* cell = a_player.GetParentCell();
		if (!cell) {
			return false;  // between cells, e.g. during a loading screen
		}

		if (cell->IsInteriorCell()) {
			// Leave the position alone: the map keeps showing the way in.
			CopyText(a_data.place, cell->GetName());
			a_data.interior = 1;
			return true;
		}

		const auto* world = a_player.GetWorldspace();
		if (!world) {
			return false;
		}
		const auto position = a_player.GetPosition();
		a_data.x = position.x;
		a_data.y = position.y;
		a_data.heading = std::fmod(RE::rad_to_deg(a_player.GetAngleZ()) + 360.0f, 360.0f);
		mapWorld = MarkerTracker::FindMapWorld(world);
		CopyText(a_data.mapWorld, mapWorld->GetFormEditorID());
		CopyText(a_data.place, world->GetName());
		a_data.interior = 0;
		return true;
	}

	void Track(const RE::PlayerCharacter& a_player)
	{
		const std::string oldPlace = current.place;
		const auto        wasInterior = current.interior;
		if (!ReadPlayer(a_player, current)) {
			return;
		}
		MapKeys::Store(current);
		MapApp::Publish(current);
		MarkerTracker::Update(a_player, mapWorld);

		if (oldPlace != current.place || wasInterior != current.interior) {
			SKSE::log::info("Now in \"{}\" ({}), map: \"{}\"", current.place,
				current.interior ? "interior" : "exterior", current.mapWorld);
		}
	}

	// The game calls PlayerCharacter::Update every frame, on its main thread, so
	// the player is safe to read here. We put our function in its place, and
	// always call the original first.
	struct UpdateHook
	{
		static void Thunk(RE::PlayerCharacter* a_this, float a_delta)
		{
			original(a_this, a_delta);
			Track(*a_this);
		}

		static inline REL::Relocation<decltype(Thunk)> original;
		static constexpr std::size_t                   index = 0xAD;  // slot of Update in the vtable
	};
}

void PlayerTracker::Install()
{
	REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_PlayerCharacter[0] };
	UpdateHook::original = vtable.write_vfunc(UpdateHook::index, UpdateHook::Thunk);
	SKSE::log::info("Player tracking is on.");
}

void PlayerTracker::Reset()
{
	current = {};
	mapWorld = nullptr;
	MarkerTracker::Reset();
	MapKeys::Store(current);
	MapApp::Publish(current);
}
