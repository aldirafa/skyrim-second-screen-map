#include "MapView.h"

#include "MarkerLayer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <utility>

using Microsoft::WRL::ComPtr;

namespace
{
	constexpr float kCellSize = 4096.0f;

	// Center of the view along one axis: follow the player, but stop at the map's edge.
	float ClampCenter(float a_player, float a_min, float a_max, float a_viewSize)
	{
		if (a_max - a_min <= a_viewSize) {
			return (a_min + a_max) / 2;
		}
		return std::clamp(a_player, a_min + a_viewSize / 2, a_max - a_viewSize / 2);
	}

	// Game units to pixels. North is up in the game, but pixel rows count downwards.
	D2D1_POINT_2F ToScreen(float a_x, float a_y, D2D1_POINT_2F a_center, float a_scale, D2D1_SIZE_F a_size)
	{
		return { a_size.width / 2 + (a_x - a_center.x) * a_scale,
			a_size.height / 2 - (a_y - a_center.y) * a_scale };
	}
}

MapView::MapView(std::filesystem::path a_mapsFolder, std::filesystem::path a_dataFolder, IWICImagingFactory* a_wic, IDWriteFactory* a_dwrite) :
	_mapsFolder(std::move(a_mapsFolder)), _dataFolder(std::move(a_dataFolder)), _wic(a_wic), _dwrite(a_dwrite)
{}

MapView::~MapView()
{
	StopTerrain();
}

void MapView::ReleaseTargetResources()
{
	StopTerrain();
	_image.Reset();
	_worldLoaded = false;
}

void MapView::LoadWorld(ID2D1RenderTarget& a_target, const std::wstring& a_world)
{
	StopTerrain();
	_worldLoaded = true;
	_world = a_world;
	_image.Reset();
	_note.clear();

	const auto ini = _mapsFolder / L"maps.ini";
	const auto edge = [&](const wchar_t* a_key, int a_default) {
		return static_cast<int>(GetPrivateProfileIntW(a_world.c_str(), a_key, a_default, ini.c_str())) * kCellSize;
	};
	_bounds = { edge(L"West", -64), edge(L"East", 64), edge(L"South", -64), edge(L"North", 64) };

	wchar_t name[MAX_PATH]{};
	GetPrivateProfileStringW(a_world.c_str(), L"Image", L"", name, MAX_PATH, ini.c_str());
	if (name[0]) {
		LoadPicture(a_target, name);
	} else if (_dataFolder.empty()) {
		_note = L"Skyrim's Data folder is not known";
	} else {
		StartTerrain(a_world);
	}
}

void MapView::LoadPicture(ID2D1RenderTarget& a_target, const std::wstring& a_name)
{
	const auto                    file = _mapsFolder / a_name;
	ComPtr<IWICBitmapDecoder>     decoder;
	ComPtr<IWICBitmapFrameDecode> frame;
	ComPtr<IWICFormatConverter>   converter;
	if (!std::filesystem::exists(file)) {
		_note = a_name + L" not found";
	} else if (FAILED(_wic->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) ||
			   FAILED(decoder->GetFrame(0, &frame)) ||
			   FAILED(_wic->CreateFormatConverter(&converter)) ||
			   FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) ||
			   FAILED(a_target.CreateBitmapFromWicBitmap(converter.Get(), &_image))) {
		_image.Reset();
		_note = std::format(L"{} could not be opened (limit here: {} px per side)", a_name, a_target.GetMaximumBitmapSize());
	}
}

void MapView::StartTerrain(const std::wstring& a_world)
{
	_note = L"building the map...";
	_terrainStop = {};

	// Worldspace editor IDs are plain ASCII.
	std::string world;
	for (const auto c : a_world) {
		world.push_back(static_cast<char>(c));
	}
	_terrain = std::async(std::launch::async, [data = _dataFolder, world, stop = _terrainStop.get_token()] {
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);  // the game goes first
		return BuildTerrainMap(data, world, stop);
	});
}

void MapView::StopTerrain()
{
	_terrainStop.request_stop();
	_terrain = {};  // waits for the thread, which stops at the next tile
}

void MapView::WaitForTerrain() const
{
	if (_terrain.valid()) {
		_terrain.wait();
	}
}

void MapView::FinishTerrain(ID2D1RenderTarget& a_target)
{
	if (!_terrain.valid() || _terrain.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
		return;
	}
	const auto map = _terrain.get();
	if (!map.error.empty()) {
		_note.assign(map.error.begin(), map.error.end());
		return;
	}

	const auto properties = D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
	if (FAILED(a_target.CreateBitmap(D2D1::SizeU(map.width, map.height), map.bgra.data(), map.width * 4, properties, &_image))) {
		_note = std::format(L"the map is too large for this graphics card ({}x{} px)", map.width, map.height);
		return;
	}
	_bounds = { map.west * kCellSize, map.east * kCellSize, map.south * kCellSize, map.north * kCellSize };
	_note.clear();
}

void MapView::Draw(ID2D1RenderTarget& a_target, const PlayerState& a_player, const std::vector<MapMarker>& a_markers, float a_uiScale)
{
	if (a_player.mapWorld.empty()) {
		// Main menu, or a save that starts indoors.
		a_target.SetTransform(D2D1::Matrix3x2F::Identity());
		a_target.Clear(D2D1::ColorF(0x14171A));
		ComPtr<ID2D1SolidColorBrush> textBrush;
		if (SUCCEEDED(a_target.CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &textBrush))) {
			DrawLabel(a_target, *textBrush.Get(), a_player.place.empty() ? L"Waiting for a game to load" : a_player.place + L"   |   go outside to show the map", a_uiScale);
		}
		return;
	}

	if (!_worldLoaded || _world != a_player.mapWorld) {
		LoadWorld(a_target, a_player.mapWorld);
	}
	FinishTerrain(a_target);

	const auto size = a_target.GetSize();
	const auto cells = std::max(1u, GetPrivateProfileIntW(L"View", L"CellsAcross", 24, (_mapsFolder / L"maps.ini").c_str()));
	const float scale = size.width / (static_cast<float>(cells) * kCellSize);  // pixels per game unit

	const D2D1_POINT_2F center{
		ClampCenter(a_player.x, _bounds.west, _bounds.east, size.width / scale),
		ClampCenter(a_player.y, _bounds.south, _bounds.north, size.height / scale)
	};

	a_target.SetTransform(D2D1::Matrix3x2F::Identity());
	a_target.Clear(D2D1::ColorF(0x14171A));

	ComPtr<ID2D1SolidColorBrush> brush;
	if (FAILED(a_target.CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &brush))) {
		return;
	}

	if (_image) {
		const auto topLeft = ToScreen(_bounds.west, _bounds.north, center, scale, size);
		const auto bottomRight = ToScreen(_bounds.east, _bounds.south, center, scale, size);
		a_target.DrawBitmap(_image.Get(), D2D1::RectF(topLeft.x, topLeft.y, bottomRight.x, bottomRight.y));
	} else {
		DrawGrid(a_target, *brush.Get(), center, scale);
	}

	DrawMarkers(a_target, *_dwrite.Get(), a_markers,
		[&](float a_x, float a_y) { return ToScreen(a_x, a_y, center, scale, size); }, a_uiScale);
	DrawPlayer(a_target, *brush.Get(), ToScreen(a_player.x, a_player.y, center, scale, size), a_player.heading, a_player.interior, a_uiScale);

	auto label = a_player.interior ? a_player.place + L" (indoors)" :
	                                 std::format(L"{}   x {:.0f}  y {:.0f}", a_player.place, a_player.x, a_player.y);
	if (!_note.empty()) {
		label += L"   |   " + _note;
	}
	DrawLabel(a_target, *brush.Get(), label, a_uiScale);
}

void MapView::DrawGrid(ID2D1RenderTarget& a_target, ID2D1SolidColorBrush& a_brush, D2D1_POINT_2F a_center, float a_scale)
{
	const auto size = a_target.GetSize();
	const auto topLeft = ToScreen(_bounds.west, _bounds.north, a_center, a_scale, size);
	const auto bottomRight = ToScreen(_bounds.east, _bounds.south, a_center, a_scale, size);

	a_brush.SetColor(D2D1::ColorF(0x23292E));
	a_target.FillRectangle(D2D1::RectF(topLeft.x, topLeft.y, bottomRight.x, bottomRight.y), &a_brush);

	// Every fifth line is brighter, to make distances easier to judge.
	const auto setLineColor = [&](int a_cell) {
		a_brush.SetColor(D2D1::ColorF(a_cell % 5 == 0 ? 0x4C5963 : 0x313A41));
	};
	for (int cell = static_cast<int>(_bounds.west / kCellSize); cell <= static_cast<int>(_bounds.east / kCellSize); ++cell) {
		const float x = ToScreen(cell * kCellSize, 0, a_center, a_scale, size).x;
		setLineColor(cell);
		a_target.DrawLine({ x, topLeft.y }, { x, bottomRight.y }, &a_brush);
	}
	for (int cell = static_cast<int>(_bounds.south / kCellSize); cell <= static_cast<int>(_bounds.north / kCellSize); ++cell) {
		const float y = ToScreen(0, cell * kCellSize, a_center, a_scale, size).y;
		setLineColor(cell);
		a_target.DrawLine({ topLeft.x, y }, { bottomRight.x, y }, &a_brush);
	}
}

void MapView::DrawPlayer(ID2D1RenderTarget& a_target, ID2D1SolidColorBrush& a_brush, D2D1_POINT_2F a_at, float a_heading, bool a_dimmed, float a_uiScale)
{
	ComPtr<ID2D1Factory>      factory;
	ComPtr<ID2D1PathGeometry> arrow;
	ComPtr<ID2D1GeometrySink> sink;
	a_target.GetFactory(&factory);
	if (FAILED(factory->CreatePathGeometry(&arrow)) || FAILED(arrow->Open(&sink))) {
		return;
	}

	// An arrow around (0, 0) that points up, which is north.
	const D2D1_POINT_2F rest[]{ { 12, 14 }, { 0, 7 }, { -12, 14 } };
	sink->BeginFigure({ 0, -18 }, D2D1_FIGURE_BEGIN_FILLED);
	sink->AddLines(rest, ARRAYSIZE(rest));
	sink->EndFigure(D2D1_FIGURE_END_CLOSED);
	if (FAILED(sink->Close())) {
		return;
	}

	a_target.SetTransform(
		D2D1::Matrix3x2F::Scale(a_uiScale, a_uiScale) *
		D2D1::Matrix3x2F::Rotation(a_heading) *
		D2D1::Matrix3x2F::Translation(a_at.x, a_at.y));
	a_brush.SetColor(D2D1::ColorF(a_dimmed ? 0x8C97A0 : 0xF2C14E));
	a_target.FillGeometry(arrow.Get(), &a_brush);
	a_brush.SetColor(D2D1::ColorF(0x14171A));
	a_target.DrawGeometry(arrow.Get(), &a_brush, 2.0f);
	a_target.SetTransform(D2D1::Matrix3x2F::Identity());
}

void MapView::DrawLabel(ID2D1RenderTarget& a_target, ID2D1SolidColorBrush& a_brush, const std::wstring& a_text, float a_uiScale)
{
	ComPtr<IDWriteTextFormat> format;
	ComPtr<IDWriteTextLayout> layout;
	DWRITE_TEXT_METRICS       metrics{};
	const auto                size = a_target.GetSize();
	if (FAILED(_dwrite->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
			DWRITE_FONT_STRETCH_NORMAL, 18.0f * a_uiScale, L"en-us", &format)) ||
		FAILED(_dwrite->CreateTextLayout(a_text.c_str(), static_cast<UINT32>(a_text.size()), format.Get(),
			size.width * 0.9f, size.height, &layout)) ||
		FAILED(layout->GetMetrics(&metrics))) {
		return;
	}

	const float         pad = 10.0f * a_uiScale;
	const D2D1_POINT_2F at{ pad * 2, size.height - metrics.height - pad * 2 };
	a_brush.SetColor(D2D1::ColorF(0x14171A, 0.8f));
	a_target.FillRectangle(D2D1::RectF(at.x - pad, at.y - pad / 2, at.x + metrics.width + pad, at.y + metrics.height + pad / 2), &a_brush);
	a_brush.SetColor(D2D1::ColorF(0xE6E8EA));
	a_target.DrawTextLayout(at, layout.Get(), &a_brush);
}
