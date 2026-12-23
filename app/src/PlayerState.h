#pragma once

#include <string>

struct PlayerState
{
	float        x{};        // east  (+) / west  (-), in game units
	float        y{};        // north (+) / south (-)
	float        heading{};  // degrees clockwise: 0 = north, 90 = east
	std::wstring place;
	std::wstring mapWorld;   // which section of maps.ini to use; empty = unknown
	bool         interior{}; // x, y and heading are then from just before going in
};
