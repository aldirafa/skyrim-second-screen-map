// Uses the real Windows headers, which do not mix well with CommonLibSSE-NG's.
// That is why this file is built without pch.h and knows nothing about Skyrim.
#include "MapApp.h"

#include "SharedState.h"

#include <windows.h>

namespace
{
	SharedState* shared = nullptr;
}

bool MapApp::HasSecondMonitor()
{
	return GetSystemMetrics(SM_CMONITORS) > 1;
}

unsigned long MapApp::Connect()
{
	// INVALID_HANDLE_VALUE means: plain memory, not backed by a file on disk.
	// Handle and view stay open on purpose; Windows cleans up when the game exits.
	const HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
		sizeof(SharedState), SharedStateName(GetCurrentProcessId()).c_str());
	if (!mapping) {
		return GetLastError();
	}
	// New shared memory is all zeros, which is a valid empty SharedState.
	shared = static_cast<SharedState*>(MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedState)));
	return shared ? 0 : GetLastError();
}

unsigned long MapApp::Launch(const std::filesystem::path& a_exe, const std::wstring& a_extraArguments)
{
	std::wstring command = L"\"" + a_exe.wstring() + L"\" --game " + std::to_wstring(GetCurrentProcessId());
	if (!a_extraArguments.empty()) {
		command += L" " + a_extraArguments;
	}

	STARTUPINFOW        startup{ .cb = sizeof(startup) };
	PROCESS_INFORMATION process{};
	if (!CreateProcessW(a_exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process)) {
		return GetLastError();
	}
	CloseHandle(process.hThread);
	CloseHandle(process.hProcess);
	return 0;
}

void MapApp::Publish(const MapData& a_data)
{
	if (shared) {
		shared->player.Write(a_data);
	}
}

void MapApp::Publish(const MarkerList& a_markers)
{
	if (shared) {
		shared->markers.Write(a_markers);
	}
}

std::filesystem::path MapApp::DataFolder()
{
	std::wstring game(32768, L'\0');
	game.resize(GetModuleFileNameW(nullptr, game.data(), static_cast<DWORD>(game.size())));
	return std::filesystem::path(game).parent_path() / L"Data";
}

std::filesystem::path MapApp::DefaultPath()
{
	return DataFolder() / L"SKSE" / L"Plugins" / L"SecondScreenMap" / L"SecondScreenMapApp.exe";
}

unsigned long MapApp::ReadSetting(const wchar_t* a_section, const wchar_t* a_name, unsigned long a_default)
{
	const auto file = DefaultPath().parent_path() / L"maps" / L"maps.ini";
	wchar_t    text[32]{};
	GetPrivateProfileStringW(a_section, a_name, L"", text, ARRAYSIZE(text), file.c_str());
	wchar_t*   end = text;
	const auto value = wcstoul(text, &end, 0);
	return end == text ? a_default : value;
}
