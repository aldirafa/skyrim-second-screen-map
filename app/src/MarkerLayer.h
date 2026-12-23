#pragma once

#include "PlayerState.h"

#include <windows.h>

#include <d2d1.h>
#include <dwrite.h>

#include <functional>
#include <vector>

// Draws the markers and their names. a_toScreen turns a game position into pixels.
void DrawMarkers(ID2D1RenderTarget& a_target, IDWriteFactory& a_dwrite, const std::vector<MapMarker>& a_markers,
	const std::function<D2D1_POINT_2F(float, float)>& a_toScreen, float a_uiScale);
