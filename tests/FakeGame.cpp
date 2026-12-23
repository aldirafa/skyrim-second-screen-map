// Usage: FakeGame <SecondScreenMapApp.exe> <empty|outdoors|indoors|moved> <seconds> [app arguments]
#include "MapApp.h"
#include "SharedState.h"

#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

int wmain(int a_argc, wchar_t** a_argv)
{
	if (a_argc < 4) {
		return 1;
	}
	const std::wstring scene = a_argv[2];
	std::wstring       extra;
	for (int i = 4; i < a_argc; ++i) {
		extra += (i > 4 ? L" " : L"") + std::wstring(a_argv[i]);
	}

	if (const auto error = MapApp::Connect()) {
		std::printf("Connect failed: %lu\n", error);
		return 2;
	}

	MapData data;
	if (scene != L"empty") {
		data.x = 21897;
		data.y = -7901;
		data.heading = 181;
		CopyText(data.mapWorld, "Tamriel");
		CopyText(data.place, "Whiterun");
	}
	if (scene == L"indoors") {
		CopyText(data.place, "Breezehome \xC3\xA9");  // UTF-8, to check accents too
		data.interior = 1;
	}
	if (scene == L"moved") {
		data.keyMilliseconds[kZoomOut] = 1000;
		data.keyMilliseconds[kMoveNorth] = 400;
	}
	MapApp::Publish(data);

	static MarkerList list;
	const auto        add = [&](float a_x, float a_y, MarkerKind a_kind, bool a_discovered, const char* a_name) {
		auto& marker = list.markers[list.count++];
		marker = { a_x, a_y, a_kind, a_discovered };
		CopyText(marker.name, a_name);
	};
	if (scene != L"empty") {
		add(21000, -7000, MarkerKind::City, true, "Whiterun");
		add(21500, -7400, MarkerKind::Place, true, "HIDDEN: overlaps Whiterun");
		add(10000, 3000, MarkerKind::Fort, true, "Fort");
		add(30000, 6000, MarkerKind::Cave, false, "Cave, not discovered");
		add(33000, -16000, MarkerKind::Ruin, true, "Ruin");
		add(12000, -18000, MarkerKind::Town, true, "Town");
		add(300000, 90000, MarkerKind::QuestTarget, true, "Quest far to the east");
		add(-9000, -12000, MarkerKind::QuestTarget, true, "Quest nearby");
		add(24000, -200000, MarkerKind::PlayerSet, true, "");
		add(500000, 500000, MarkerKind::City, true, "HIDDEN: off the screen");
	}
	MapApp::Publish(list);

	if (const auto error = MapApp::Launch(a_argv[1], extra)) {
		std::printf("Launch failed: %lu\n", error);
		return 3;
	}
	std::this_thread::sleep_for(std::chrono::seconds(std::stoi(a_argv[3])));
	return 0;
}
