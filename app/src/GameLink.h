#pragma once

#include "PlayerState.h"
#include "SharedState.h"

#include <windows.h>

#include <memory>
#include <vector>

// The app's end of the connection to the plugin.
class GameLink
{
public:
	GameLink() = default;
	~GameLink();
	GameLink(const GameLink&) = delete;
	GameLink& operator=(const GameLink&) = delete;

	bool        Open(DWORD a_gameProcessId);
	bool        IsOpen() const { return _shared != nullptr; }
	bool        GameHasExited() const;
	PlayerState Read();

	const std::vector<MapMarker>& ReadMarkers();

private:
	HANDLE             _game{};
	HANDLE             _mapping{};
	const SharedState* _shared{};
	MapData            _last;

	std::uint32_t               _markersSequence{};
	std::unique_ptr<MarkerList> _buffer = std::make_unique<MarkerList>();
	std::vector<MapMarker>      _markers;
};
