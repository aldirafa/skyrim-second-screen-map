#include "MarkerTracker.h"

#include "MapApp.h"
#include "SharedState.h"

namespace
{
	const RE::TESWorldSpace*         scannedWorld = nullptr;
	std::vector<RE::ObjectRefHandle> locations;  // every map marker in scannedWorld, known or not
	std::set<RE::RefHandle>          knownHandles;  // the same ones, to find out quickly if one is new
	MarkerList                       published;

	std::chrono::steady_clock::time_point nextUpdate;

	// Where each quest target was last seen on the map. While the player is
	// indoors the game only knows the way to the next door, not the way outside.
	std::map<const RE::TESQuestTarget*, RE::NiPoint3> lastTargetPosition;

	void Add(MarkerList& a_list, const RE::NiPoint3& a_position, MarkerKind a_kind, bool a_discovered, std::string_view a_name)
	{
		if (a_list.count == std::size(a_list.markers)) {
			return;
		}
		auto& marker = a_list.markers[a_list.count++];
		marker.x = a_position.x;
		marker.y = a_position.y;
		marker.kind = a_kind;
		marker.discovered = a_discovered;
		CopyText(marker.name, a_name);
	}

	MarkerKind KindOf(RE::MARKER_TYPE a_type)
	{
		using enum RE::MARKER_TYPE;
		if (a_type >= kRiftenCastle && a_type <= kDawnstarCapitol) {
			return MarkerKind::City;
		}
		switch (a_type) {
		case kCity:
			return MarkerKind::City;
		case kTown:
		case kSettlement:
		case kOrcStronghold:
		case kDLC02RavenRock:
			return MarkerKind::Town;
		case kCave:
		case kMine:
		case kGrove:
		case kDragonLair:
			return MarkerKind::Cave;
		case kFort:
		case kCamp:
		case kImperialCamp:
		case kStormcloakCamp:
		case kImperialTower:
		case kGiantCamp:
		case kDLC02CastleKarstaag:
			return MarkerKind::Fort;
		case kNordicRuin:
		case kDwemerRuin:
		case kNordicTower:
		case kNordicDwelling:
		case kDLC02MiraakTemple:
			return MarkerKind::Ruin;
		default:
			return MarkerKind::Place;
		}
	}

	bool IsOnMap(const RE::TESObjectREFR* a_ref, const RE::TESWorldSpace& a_mapWorld)
	{
		const auto* world = a_ref ? a_ref->GetWorldspace() : nullptr;
		return world && MarkerTracker::FindMapWorld(world) == &a_mapWorld;
	}

	void AddIfLocation(RE::TESObjectREFR* a_ref)
	{
		if (a_ref && a_ref->extraList.HasType<RE::ExtraMapMarker>()) {
			const auto handle = a_ref->CreateRefHandle();
			if (handle && knownHandles.insert(handle.native_handle()).second) {
				locations.push_back(handle);
			}
		}
	}

	// Looks through every object that is always loaded, so it runs only when the map changes.
	//
	// Do not use TESWorldSpace::fixedPersistentRefMap here: CommonLibSSE-NG 22.3.0
	// declares its values as arrays, but they are pointers to arrays. Reading it
	// crashes the game.
	void FindLocations(const RE::TESWorldSpace& a_world)
	{
		if (!a_world.persistentCell) {
			return;
		}
		// Copy first: nothing else should happen while the cell is locked.
		std::vector<RE::NiPointer<RE::TESObjectREFR>> refs;
		a_world.persistentCell->ForEachReference([&](RE::TESObjectREFR* a_ref) {
			refs.emplace_back(a_ref);
			return RE::BSContainer::ForEachResult::kContinue;
		});
		for (const auto& ref : refs) {
			AddIfLocation(ref.get());
		}
	}

	// The game's own list for its compass and map. It has the markers near the
	// player, which are not in the persistent cell while their own cell is loaded.
	// The game can fill it later than we first look, so this runs every time.
	void FindCurrentLocations(const RE::PlayerCharacter& a_player, const RE::TESWorldSpace& a_world)
	{
		for (const auto& handle : a_player.GetPlayerRuntimeData().currentMapMarkers) {
			if (!handle || knownHandles.contains(handle.native_handle())) {
				continue;
			}
			const auto ref = handle.get();
			if (IsOnMap(ref.get(), a_world)) {
				AddIfLocation(ref.get());
			}
		}
	}

	void AddLocations(MarkerList& a_list)
	{
		using Flag = RE::MapMarkerData::Flag;
		for (const auto& handle : locations) {
			const auto ref = handle.get();
			if (!ref || ref->IsDisabled()) {
				continue;
			}
			const auto* extra = ref->extraList.GetByType<RE::ExtraMapMarker>();
			const auto* marker = extra ? extra->mapData : nullptr;
			if (marker && marker->flags.any(Flag::kVisible)) {
				Add(a_list, ref->GetPosition(), KindOf(static_cast<RE::MARKER_TYPE>(marker->type.underlying())),
					marker->flags.any(Flag::kCanTravelTo), marker->locationName.GetFullName());
			}
		}
	}

	std::optional<RE::NiPoint3> FindOnMap(RE::TESQuestTarget& a_target, const RE::TESQuest& a_quest, const RE::TESWorldSpace& a_mapWorld)
	{
		// The target itself, if it is outdoors.
		RE::ObjectRefHandle handle;
		const auto          target = a_target.GetTargetRef(handle, true, &a_quest).get();
		if (IsOnMap(target.get(), a_mapWorld)) {
			return target->GetPosition();
		}
		// Otherwise the door that leads there, which is what the compass points at.
		RE::ObjectRefHandle doorHandle;
		const auto          door = a_target.GetTrackingRef(doorHandle, &a_quest).get();
		if (IsOnMap(door.get(), a_mapWorld)) {
			return door->GetPosition();
		}
		if (const auto last = lastTargetPosition.find(&a_target); last != lastTargetPosition.end()) {
			return last->second;
		}
		// Otherwise the map marker of the dungeon or town it belongs to.
		const auto* cell = target ? target->GetParentCell() : nullptr;
		for (const auto* location = cell ? cell->GetLocation() : nullptr; location; location = location->parentLoc) {
			const auto marker = location->worldLocMarker.get();
			if (IsOnMap(marker.get(), a_mapWorld)) {
				return marker->GetPosition();
			}
		}
		return std::nullopt;
	}

	void AddQuestTargets(MarkerList& a_list, const RE::PlayerCharacter& a_player, const RE::TESWorldSpace& a_mapWorld)
	{
		// The game keeps this list for its compass: only quests the player is
		// following, only steps that are not done. Copy it, then let go of the lock.
		std::vector<std::pair<RE::TESQuest*, RE::TESQuestTarget*>> targets;
		{
			auto&               player = const_cast<RE::PlayerCharacter&>(a_player);
			RE::BSSpinLockGuard lock(player.GetQuestTargetsLock());
			for (const auto& [quest, list] : player.GetQuestTargets()) {
				if (!quest || !list) {
					continue;
				}
				for (auto* target : *list) {
					if (target) {
						targets.emplace_back(quest, target);
					}
				}
			}
		}

		for (const auto& [quest, target] : targets) {
			if (const auto position = FindOnMap(*target, *quest, a_mapWorld)) {
				lastTargetPosition[target] = *position;
				const std::string_view name = quest->GetFullName() ? quest->GetFullName() : "";
				Add(a_list, *position, MarkerKind::QuestTarget, true, name.empty() ? "Miscellaneous" : name);
			}
		}
	}
}

const RE::TESWorldSpace* MarkerTracker::FindMapWorld(const RE::TESWorldSpace* a_world)
{
	while (a_world->parentWorld &&
		   a_world->parentUseFlags.any(RE::TESWorldSpace::ParentUseFlag::kUseMapData)) {
		a_world = a_world->parentWorld;
	}
	return a_world;
}

void MarkerTracker::Update(const RE::PlayerCharacter& a_player, const RE::TESWorldSpace* a_mapWorld)
{
	const auto now = std::chrono::steady_clock::now();
	if (!a_mapWorld || (a_mapWorld == scannedWorld && now < nextUpdate)) {
		return;
	}
	nextUpdate = now + 1s;

	// The log is written line by line, so after a crash it shows how far we got.
	const bool newWorld = a_mapWorld != scannedWorld;
	if (newWorld) {
		SKSE::log::info("Looking for map markers in {}.", a_mapWorld->GetFormEditorID());
		scannedWorld = a_mapWorld;
		lastTargetPosition.clear();
		locations.clear();
		knownHandles.clear();
		FindLocations(*a_mapWorld);
		SKSE::log::info("Found {} in the persistent cell.", locations.size());
	}
	FindCurrentLocations(a_player, *a_mapWorld);
	if (newWorld) {
		SKSE::log::info("Found {} map markers in total. Reading quest targets.", locations.size());
	}

	static MarkerList list;  // too large for the stack
	list = {};
	// If there are ever too many, places are what gets left out.
	AddQuestTargets(list, a_player, *a_mapWorld);
	if (const auto marker = a_player.GetInfoRuntimeData().playerMapMarker.get(); IsOnMap(marker.get(), *a_mapWorld)) {
		Add(list, marker->GetPosition(), MarkerKind::PlayerSet, true, "");
	}
	AddLocations(list);
	if (newWorld) {
		SKSE::log::info("Showing {} markers.", list.count);
	}

	if (std::memcmp(&list, &published, sizeof(list)) != 0) {
		published = list;
		MapApp::Publish(published);
	}
}

void MarkerTracker::Reset()
{
	scannedWorld = nullptr;
	locations.clear();
	knownHandles.clear();
	lastTargetPosition.clear();
	published = {};
	MapApp::Publish(published);
}
