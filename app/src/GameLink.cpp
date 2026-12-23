#include "GameLink.h"

namespace
{
	std::wstring FromUtf8(const char* a_text)
	{
		const int length = MultiByteToWideChar(CP_UTF8, 0, a_text, -1, nullptr, 0);
		if (length <= 1) {
			return {};
		}
		std::wstring result(static_cast<std::size_t>(length), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, a_text, -1, result.data(), length);
		result.pop_back();  // the terminating zero
		return result;
	}
}

GameLink::~GameLink()
{
	if (_shared) {
		UnmapViewOfFile(_shared);
	}
	if (_mapping) {
		CloseHandle(_mapping);
	}
	if (_game) {
		CloseHandle(_game);
	}
}

bool GameLink::Open(DWORD a_gameProcessId)
{
	_game = OpenProcess(SYNCHRONIZE, FALSE, a_gameProcessId);
	_mapping = OpenFileMappingW(FILE_MAP_READ, FALSE, SharedStateName(a_gameProcessId).c_str());
	if (_game && _mapping) {
		_shared = static_cast<const SharedState*>(MapViewOfFile(_mapping, FILE_MAP_READ, 0, 0, sizeof(SharedState)));
	}
	return IsOpen();
}

bool GameLink::GameHasExited() const
{
	// A process handle becomes "signaled" once the process ends, even after a crash.
	return _game && WaitForSingleObject(_game, 0) == WAIT_OBJECT_0;
}

PlayerState GameLink::Read()
{
	_shared->Read(_last);  // on failure _last keeps the previous frame
	return { _last.x, _last.y, _last.heading, FromUtf8(_last.place), FromUtf8(_last.mapWorld), _last.interior != 0 };
}
