#include "MarkerLayer.h"

#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using Microsoft::WRL::ComPtr;

namespace
{
	struct Style
	{
		int      corners;  // 0 = circle
		float    radius;
		UINT32   color;
		int      importance;  // who gets space for its name first
	};

	Style StyleOf(MarkerKind a_kind)
	{
		switch (a_kind) {
		case MarkerKind::QuestTarget: return { 4, 11, 0x5AD1E6, 5 };
		case MarkerKind::PlayerSet: return { 4, 11, 0xE36BD0, 4 };
		case MarkerKind::City: return { 0, 9, 0xF4EBD0, 3 };
		case MarkerKind::Town: return { 0, 7, 0xF4EBD0, 2 };
		case MarkerKind::Fort: return { 5, 7, 0xE58A6B, 1 };
		case MarkerKind::Cave: return { 3, 7, 0xC9A67A, 1 };
		case MarkerKind::Ruin: return { 6, 7, 0xA9BFD6, 1 };
		default: return { 0, 5, 0xC8CDC2, 0 };
		}
	}

	bool Overlap(const D2D1_RECT_F& a_first, const D2D1_RECT_F& a_second)
	{
		return a_first.left < a_second.right && a_second.left < a_first.right &&
		       a_first.top < a_second.bottom && a_second.top < a_first.bottom;
	}

	class Painter
	{
	public:
		Painter(ID2D1RenderTarget& a_target, IDWriteFactory& a_dwrite, float a_uiScale) :
			_target(a_target), _dwrite(a_dwrite), _uiScale(a_uiScale)
		{}

		bool Prepare()
		{
			_target.GetFactory(&_factory);
			return SUCCEEDED(_target.CreateSolidColorBrush(D2D1::ColorF(0), &_brush)) &&
			       SUCCEEDED(_dwrite.CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
					   DWRITE_FONT_STRETCH_NORMAL, 14.0f * _uiScale, L"en-us", &_format)) &&
			       SUCCEEDED(_format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
		}

		// Filled if the player has been there, hollow if it is only known by name.
		void Symbol(D2D1_POINT_2F a_at, const Style& a_style, bool a_filled)
		{
			const auto shape = Shape(a_at, a_style);
			if (!shape) {
				return;
			}
			_brush->SetColor(D2D1::ColorF(0x14171A));
			_target.DrawGeometry(shape.Get(), _brush.Get(), (a_filled ? 3.0f : 5.0f) * _uiScale);
			_brush->SetColor(a_filled ? D2D1::ColorF(a_style.color) : D2D1::ColorF(0x14171A, 0.6f));
			_target.FillGeometry(shape.Get(), _brush.Get());
			if (!a_filled) {
				_brush->SetColor(D2D1::ColorF(a_style.color));
				_target.DrawGeometry(shape.Get(), _brush.Get(), 2.0f * _uiScale);
			}
		}

		// Writes the name next to the symbol, unless it would cover another name.
		void Name(D2D1_POINT_2F a_at, const Style& a_style, const std::wstring& a_name)
		{
			ComPtr<IDWriteTextLayout> layout;
			DWRITE_TEXT_METRICS       metrics{};
			if (a_name.empty() ||
				FAILED(_dwrite.CreateTextLayout(a_name.c_str(), static_cast<UINT32>(a_name.size()), _format.Get(), 4096, 4096, &layout)) ||
				FAILED(layout->GetMetrics(&metrics))) {
				return;
			}

			const float gap = (a_style.radius + 5) * _uiScale;
			const auto  screen = _target.GetSize();
			float       left = a_at.x + gap;
			if (left + metrics.width > screen.width) {
				left = a_at.x - gap - metrics.width;  // no room on the right
			}
			const float top = std::clamp(a_at.y - metrics.height / 2, 0.0f, std::max(0.0f, screen.height - metrics.height));
			const auto  box = D2D1::RectF(left, top, left + metrics.width, top + metrics.height);
			if (std::ranges::any_of(_taken, [&](const auto& a_other) { return Overlap(box, a_other); })) {
				return;
			}
			_taken.push_back(box);

			// A dark edge keeps the text readable on snow.
			_brush->SetColor(D2D1::ColorF(0x14171A, 0.85f));
			const float edge = 1.5f * _uiScale;
			for (const auto& [dx, dy] : { std::pair{ -edge, 0.0f }, { edge, 0.0f }, { 0.0f, -edge }, { 0.0f, edge } }) {
				_target.DrawTextLayout({ left + dx, top + dy }, layout.Get(), _brush.Get());
			}
			_brush->SetColor(D2D1::ColorF(a_style.color));
			_target.DrawTextLayout({ left, top }, layout.Get(), _brush.Get());
		}

	private:
		ComPtr<ID2D1Geometry> Shape(D2D1_POINT_2F a_at, const Style& a_style)
		{
			const float radius = a_style.radius * _uiScale;
			if (a_style.corners == 0) {
				ComPtr<ID2D1EllipseGeometry> circle;
				_factory->CreateEllipseGeometry(D2D1::Ellipse(a_at, radius, radius), &circle);
				return circle;
			}
			ComPtr<ID2D1PathGeometry> path;
			ComPtr<ID2D1GeometrySink> sink;
			if (FAILED(_factory->CreatePathGeometry(&path)) || FAILED(path->Open(&sink))) {
				return nullptr;
			}
			for (int i = 0; i < a_style.corners; ++i) {
				const float         angle = 2 * std::numbers::pi_v<float> * static_cast<float>(i) / static_cast<float>(a_style.corners);
				const D2D1_POINT_2F corner{ a_at.x + radius * std::sin(angle), a_at.y - radius * std::cos(angle) };
				i == 0 ? sink->BeginFigure(corner, D2D1_FIGURE_BEGIN_FILLED) : sink->AddLine(corner);
			}
			sink->EndFigure(D2D1_FIGURE_END_CLOSED);
			return SUCCEEDED(sink->Close()) ? path : nullptr;
		}

		ID2D1RenderTarget&           _target;
		IDWriteFactory&              _dwrite;
		float                        _uiScale;
		ComPtr<ID2D1Factory>         _factory;
		ComPtr<ID2D1SolidColorBrush> _brush;
		ComPtr<IDWriteTextFormat>    _format;
		std::vector<D2D1_RECT_F>     _taken;
	};
}

void DrawMarkers(ID2D1RenderTarget& a_target, IDWriteFactory& a_dwrite, const std::vector<MapMarker>& a_markers,
	const std::function<D2D1_POINT_2F(float, float)>& a_toScreen, float a_uiScale)
{
	Painter painter(a_target, a_dwrite, a_uiScale);
	if (!painter.Prepare()) {
		return;
	}

	struct Visible
	{
		const MapMarker* marker;
		Style            style;
		D2D1_POINT_2F    at;
	};
	std::vector<Visible> visible;
	const auto           size = a_target.GetSize();
	const float          margin = 24 * a_uiScale;
	for (const auto& marker : a_markers) {
		auto       at = a_toScreen(marker.x, marker.y);
		const bool goal = marker.kind == MarkerKind::QuestTarget || marker.kind == MarkerKind::PlayerSet;
		if (goal) {
			// Too far away to see: slide it along the line to the screen's edge.
			const D2D1_POINT_2F middle{ size.width / 2, size.height / 2 };
			const float         dx = at.x - middle.x, dy = at.y - middle.y;
			const float         reach = std::max({ 1.0f, std::abs(dx) / std::max(1.0f, middle.x - margin), std::abs(dy) / std::max(1.0f, middle.y - margin) });
			at = { middle.x + dx / reach, middle.y + dy / reach };
		} else if (at.x < -margin || at.y < -margin || at.x > size.width + margin || at.y > size.height + margin) {
			continue;
		}
		visible.push_back({ &marker, StyleOf(marker.kind), at });
	}

	// Names: the most important first. Symbols: the most important last, on top.
	std::ranges::stable_sort(visible, std::greater{}, [](const Visible& a_item) { return a_item.style.importance; });
	for (const auto& item : visible) {
		painter.Name(item.at, item.style, item.marker->name);
	}
	for (auto item = visible.rbegin(); item != visible.rend(); ++item) {
		painter.Symbol(item->at, item->style, item->marker->discovered);
	}
}
