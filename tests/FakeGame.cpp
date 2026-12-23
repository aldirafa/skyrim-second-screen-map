// Usage: FakeGame <SecondScreenMapApp.exe> <empty|outdoors|indoors> <seconds> [app arguments]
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
	MapApp::Publish(data);

	if (const auto error = MapApp::Launch(a_argv[1], extra)) {
		std::printf("Launch failed: %lu\n", error);
		return 3;
	}
	std::this_thread::sleep_for(std::chrono::seconds(std::stoi(a_argv[3])));
	return 0;
}
