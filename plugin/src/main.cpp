#include "MapApp.h"
#include "MapKeys.h"
#include "PlayerTracker.h"

static void Start()
{
	if (!MapApp::HasSecondMonitor()) {
		SKSE::log::info("Only one monitor found, so the map stays off.");
		return;
	}
	if (const auto error = MapApp::Connect()) {
		SKSE::log::error("Could not create shared memory (Windows error {}).", error);
		return;
	}
	if (const auto error = MapApp::Launch(MapApp::DefaultPath(), L"--data \"" + MapApp::DataFolder().wstring() + L"\"")) {
		SKSE::log::error("Could not start SecondScreenMapApp.exe (Windows error {}).", error);
		return;
	}
	SKSE::log::info("Map app started.");
	PlayerTracker::Install();
	MapKeys::Install();
}

// SKSE broadcasts messages as the game starts up. Most of the game's own objects
// (console, player, forms) are not safe to touch before kDataLoaded.
static void OnMessage(SKSE::MessagingInterface::Message* a_msg)
{
	switch (a_msg->type) {
	case SKSE::MessagingInterface::kDataLoaded:
		Start();
		break;
	case SKSE::MessagingInterface::kPreLoadGame:
	case SKSE::MessagingInterface::kNewGame:
		PlayerTracker::Reset();
		break;
	default:
		break;
	}
}

// SKSE calls this once, right after it loads the DLL.
// Returning false tells SKSE that the plugin failed to load.
SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	// Also opens the log file: <Documents>/My Games/Skyrim Special Edition GOG/SKSE/SecondScreenMap.log
	SKSE::Init(a_skse);

	if (REL::Module::IsVR()) {
		SKSE::log::critical("Skyrim VR is not supported.");  // its vtables are laid out differently
		return false;
	}

	if (!SKSE::GetMessagingInterface()->RegisterListener(OnMessage)) {
		SKSE::log::critical("Could not register for SKSE messages.");
		return false;
	}
	return true;
}
