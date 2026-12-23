#pragma once

#include "PlayerState.h"

#include <cmath>
#include <iterator>

// Made-up markers for the demo.
inline const std::vector<MapMarker>& DemoMarkers()
{
	static const std::vector<MapMarker> markers{
		{ 20000, -7400, MarkerKind::City, true, L"City" },
		{ 16725, -10500, MarkerKind::Place, true, L"Stables" },
		{ 9000, 2000, MarkerKind::Fort, true, L"Fort" },
		{ 26000, 3000, MarkerKind::Cave, false, L"Undiscovered cave" },
		{ 4000, -14000, MarkerKind::Ruin, true, L"Ruin" },
		{ 33000, -13000, MarkerKind::Town, true, L"Village" },
		{ 90000, 40000, MarkerKind::QuestTarget, true, L"A quest far away" }
	};
	return markers;
}

// Used when the app is started without the game: a real walk from the Whiterun stables to
// the city gate, taken from the plugin's log at one point per second.
inline PlayerState DemoState(double a_seconds)
{
	struct Point
	{
		float x, y, heading;
	};
	static constexpr Point route[]{
		{ 16725, -9902, 323 }, { 16522, -10027, 327 }, { 16330, -9714, 335 }, { 16230, -9362, 350 },
		{ 16174, -8998, 6 }, { 16232, -8636, 12 }, { 16252, -8272, 341 }, { 16118, -7912, 339 },
		{ 15985, -7567, 339 }, { 15869, -7222, 356 }, { 15852, -6849, 357 }, { 15835, -6478, 357 },
		{ 15815, -6118, 356 }, { 15769, -5606, 82 }, { 16064, -5442, 56 }, { 16064, -5025, 338 },
		{ 15917, -4706, 26 }, { 16160, -4446, 40 }, { 16507, -4330, 76 }, { 16867, -4263, 79 },
		{ 17199, -4350, 117 }, { 17485, -4578, 139 }, { 17760, -4726, 124 }, { 18078, -4837, 143 },
		{ 18145, -5190, 182 }, { 18134, -5561, 182 }, { 18126, -5936, 181 }, { 18121, -6301, 181 },
		{ 18104, -6659, 143 }, { 18233, -6996, 93 }, { 18569, -6998, 65 }, { 18801, -7019, 105 },
		{ 19001, -7332, 98 }, { 19259, -7387, 90 }
	};

	const double t = std::fmod(a_seconds, static_cast<double>(std::size(route) - 1));
	const auto   i = static_cast<std::size_t>(t);
	const auto   f = static_cast<float>(t - static_cast<double>(i));
	const auto&  a = route[i];
	const auto&  b = route[i + 1];

	// Turn the short way round: from 350 to 6 degrees is +16, not -344.
	const float turn = std::remainder(b.heading - a.heading, 360.0f);
	return { std::lerp(a.x, b.x, f), std::lerp(a.y, b.y, f), a.heading + turn * f, L"Skyrim (demo)", L"Tamriel", false };
}
