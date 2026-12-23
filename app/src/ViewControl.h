#pragma once

#include <algorithm>
#include <cmath>

// Which part of the map is on the screen. Follows the player until the map is
// moved by hand, and again after Follow().
class ViewControl
{
public:
	struct Area
	{
		float west{}, east{}, south{}, north{};  // game units
	};

	struct View
	{
		float x{}, y{};  // game position in the middle of the screen
		float scale{};   // pixels per game unit
	};

	// Above 1 zooms in, below 1 zooms out.
	void Zoom(float a_factor) { _zoom *= a_factor; }

	// In pixels: positive moves the view to the east and to the north.
	void Pan(float a_east, float a_north)
	{
		_panX += a_east;
		_panY += a_north;
	}

	void Follow() { _following = true; _panX = _panY = 0; }

	// The size a new map starts with.
	void Reset() { Follow(); _zoom = 1; }

	bool IsFollowing() const { return _following && _panX == 0 && _panY == 0; }

	// Applies everything above. a_cellsAcross is the width of the view at zoom 1.
	View Update(float a_playerX, float a_playerY, const Area& a_map, float a_width, float a_height, float a_cellsAcross)
	{
		constexpr float kCellSize = 4096.0f, kFewestCells = 4.0f;
		// All the way out shows the whole map, or the starting size if that is larger.
		const float mapCells = std::max(a_map.east - a_map.west, (a_map.north - a_map.south) * a_width / a_height) / kCellSize;
		const float mostCells = std::max({ mapCells, a_cellsAcross, kFewestCells });
		const float cells = std::clamp(a_cellsAcross / _zoom, std::min(kFewestCells, a_cellsAcross), mostCells);
		_zoom = a_cellsAcross / cells;  // so zooming back reacts at once

		View view{ _x, _y, a_width / (cells * kCellSize) };
		if (_panX != 0 || _panY != 0) {
			view.x += _panX / view.scale;
			view.y += _panY / view.scale;
			_following = false;
			_panX = _panY = 0;
		}
		if (_following) {
			view.x = a_playerX;
			view.y = a_playerY;
		}
		view.x = Clamp(view.x, a_map.west, a_map.east, a_width / view.scale);
		view.y = Clamp(view.y, a_map.south, a_map.north, a_height / view.scale);
		_x = view.x;
		_y = view.y;
		return view;
	}

private:
	// Stop at the map's edge, or center the map if it is smaller than the screen.
	static float Clamp(float a_center, float a_min, float a_max, float a_viewSize)
	{
		if (a_max - a_min <= a_viewSize) {
			return (a_min + a_max) / 2;
		}
		return std::clamp(a_center, a_min + a_viewSize / 2, a_max - a_viewSize / 2);
	}

	bool  _following = true;
	float _zoom = 1;
	float _panX{}, _panY{};
	float _x{}, _y{};
};
