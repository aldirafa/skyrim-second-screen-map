// SKSE broadcasts messages as the game starts up. Most of the game's own objects
// (console, player, forms) are not safe to touch before kDataLoaded.
static void OnMessage(SKSE::MessagingInterface::Message* a_msg)
{
	if (a_msg->type != SKSE::MessagingInterface::kDataLoaded) {
		return;
	}

	SKSE::log::info("Hello from the main menu! Game data is loaded.");

	if (auto* console = RE::ConsoleLog::GetSingleton()) {
		console->Print("SecondScreenMap: hello!");
	}
}

// SKSE calls this once, right after it loads the DLL.
// Returning false tells SKSE that the plugin failed to load.
SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	// Also opens the log file: <Documents>/My Games/Skyrim Special Edition GOG/SKSE/SecondScreenMap.log
	SKSE::Init(a_skse);

	SKSE::log::info("Hello, Skyrim {}!", a_skse->RuntimeVersion().string("."sv));

	if (!SKSE::GetMessagingInterface()->RegisterListener(OnMessage)) {
		SKSE::log::critical("Could not register for SKSE messages.");
		return false;
	}
	return true;
}
