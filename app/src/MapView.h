#pragma once

#include "PlayerState.h"
#include "TerrainMap.h"
#include "ViewControl.h"

#include <windows.h>

#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <filesystem>
#include <future>
#include <stop_token>
#include <string>

// Draws the map and the player. It only needs a Direct2D target, so the same
// code draws to the window and to a picture file.
class MapView
{
public:
	~MapView();
	MapView(std::filesystem::path a_mapsFolder, std::filesystem::path a_dataFolder, IWICImagingFactory* a_wic, IDWriteFactory* a_dwrite);

	void Draw(ID2D1RenderTarget& a_target, const PlayerState& a_player, const std::vector<MapMarker>& a_markers, float a_uiScale);

	ViewControl& Control() { return _control; }

	// Blocks until a map that is being put together is done. For snapshots.
	void WaitForTerrain() const;

	// Pictures live on the graphics card of one target. Call when that target is gone.
	void ReleaseTargetResources();

private:
	void LoadWorld(ID2D1RenderTarget& a_target, const std::wstring& a_world);
	void LoadPicture(ID2D1RenderTarget& a_target, const std::wstring& a_name);
	void StartTerrain(const std::wstring& a_world);
	void StopTerrain();
	void FinishTerrain(ID2D1RenderTarget& a_target);
	void DrawGrid(ID2D1RenderTarget& a_target, ID2D1SolidColorBrush& a_brush, D2D1_POINT_2F a_center, float a_scale);
	void DrawPlayer(ID2D1RenderTarget& a_target, ID2D1SolidColorBrush& a_brush, D2D1_POINT_2F a_at, float a_heading, bool a_dimmed, float a_uiScale);
	void DrawLabel(ID2D1RenderTarget& a_target, ID2D1SolidColorBrush& a_brush, const std::wstring& a_text, float a_uiScale);

	std::filesystem::path                      _mapsFolder;
	std::filesystem::path                      _dataFolder;
	Microsoft::WRL::ComPtr<IWICImagingFactory> _wic;
	Microsoft::WRL::ComPtr<IDWriteFactory>     _dwrite;

	bool                                 _worldLoaded{};
	std::wstring                         _world;
	ViewControl::Area                    _bounds;
	ViewControl                          _control;
	Microsoft::WRL::ComPtr<ID2D1Bitmap>  _image;  // null: draw a grid instead
	std::wstring                         _note;   // why there is no picture

	// The terrain map is built on another thread, so the window keeps moving.
	std::stop_source        _terrainStop;
	std::future<TerrainMap> _terrain;
};
