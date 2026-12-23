#include "PlayerTracker.h"

namespace
{
	struct PlayerState
	{
		float       x{};           // east  (+) / west  (-), in game units
		float       y{};           // north (+) / south (-)
		float       heading{};     // degrees clockwise: 0 = north, 90 = east
		bool        interior{};
		std::string place;         // worldspace editor ID, or the cell name indoors
		std::string mapWorld;      // worldspace whose map applies here; empty indoors

		bool operator==(const PlayerState&) const = default;
	};

	// Walled cities such as Whiterun are worldspaces of their own that borrow
	// the map of a parent (Tamriel). Climb up to the one that owns the map.
	const RE::TESWorldSpace* FindMapWorld(const RE::TESWorldSpace* a_world)
	{
		while (a_world->parentWorld &&
			   a_world->parentUseFlags.any(RE::TESWorldSpace::ParentUseFlag::kUseMapData)) {
			a_world = a_world->parentWorld;
		}
		return a_world;
	}

	std::optional<PlayerState> ReadState(const RE::PlayerCharacter& a_player)
	{
		const auto* cell = a_player.GetParentCell();
		if (!cell) {
			return std::nullopt;  // between cells, e.g. during a loading screen
		}

		const auto  position = a_player.GetPosition();
		PlayerState state;
		state.x = position.x;
		state.y = position.y;
		state.heading = std::fmod(RE::rad_to_deg(a_player.GetAngleZ()) + 360.0f, 360.0f);
		state.interior = cell->IsInteriorCell();

		if (state.interior) {
			state.place = cell->GetName();
		} else if (const auto* world = a_player.GetWorldspace()) {
			state.place = world->GetFormEditorID();
			state.mapWorld = FindMapWorld(world)->GetFormEditorID();
		} else {
			return std::nullopt;
		}
		return state;
	}

	// Logs at most once per second, and only when something changed.
	void LogState(const RE::PlayerCharacter& a_player)
	{
		static std::chrono::steady_clock::time_point nextLog;
		static std::optional<PlayerState>            lastState;

		const auto now = std::chrono::steady_clock::now();
		if (now < nextLog) {
			return;
		}
		nextLog = now + 1s;

		const auto state = ReadState(a_player);
		if (!state || state == lastState) {
			return;
		}
		lastState = state;

		if (state->interior) {
			SKSE::log::info("Interior \"{}\"  x={:.0f} y={:.0f} heading={:.0f}",
				state->place, state->x, state->y, state->heading);
		} else {
			SKSE::log::info("Exterior {} (map: {})  x={:.0f} y={:.0f} heading={:.0f}",
				state->place, state->mapWorld, state->x, state->y, state->heading);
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
			LogState(*a_this);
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
