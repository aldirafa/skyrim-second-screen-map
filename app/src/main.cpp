#include "DemoRoute.h"
#include "GameLink.h"
#include "MapView.h"
#include "Monitors.h"
#include "TerrainMap.h"

#include <shellapi.h>
#include <windowsx.h>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

using Microsoft::WRL::ComPtr;

namespace
{
	constexpr wchar_t kTitle[] = L"Second Screen Map";
	constexpr UINT_PTR kFrameTimer = 1;

	struct App
	{
		ComPtr<ID2D1Factory>          d2d;
		ComPtr<IWICImagingFactory>    wic;
		ComPtr<IDWriteFactory>        dwrite;
		ComPtr<ID2D1HwndRenderTarget> target;
		std::unique_ptr<MapView>      view;
		GameLink                      game;  // not open: play the demo route
		std::filesystem::path         data;  // Skyrim's Data folder
		bool                          windowed{};
		POINT                         dragFrom{};  // while the left mouse button is down
		std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
	};

	// 1 target unit = 1 pixel. Text and arrow are scaled for high-DPI screens separately.
	D2D1_RENDER_TARGET_PROPERTIES TargetProperties()
	{
		return D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
			D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
	}

	PlayerState CurrentState(App& a_app, double a_demoSeconds)
	{
		return a_app.game.IsOpen() ? a_app.game.Read() : DemoState(a_demoSeconds);
	}

	const std::vector<MapMarker>& CurrentMarkers(App& a_app)
	{
		return a_app.game.IsOpen() ? a_app.game.ReadMarkers() : DemoMarkers();
	}

	// The keys come from the game, or from this window when it has the keyboard.
	void UseKey(App& a_app, int a_key, float a_seconds)
	{
		auto&           view = a_app.view->Control();
		constexpr float kZoomPerSecond = 3.0f, kPixelsPerSecond = 900.0f;
		const float     distance = a_seconds * kPixelsPerSecond;
		switch (a_key) {
		case kZoomIn: view.Zoom(std::pow(kZoomPerSecond, a_seconds)); break;
		case kZoomOut: view.Zoom(std::pow(kZoomPerSecond, -a_seconds)); break;
		case kMoveNorth: view.Pan(0, distance); break;
		case kMoveSouth: view.Pan(0, -distance); break;
		case kMoveWest: view.Pan(-distance, 0); break;
		case kMoveEast: view.Pan(distance, 0); break;
		case kFollowPlayer: view.Follow(); break;
		default: break;
		}
	}

	void UseGameKeys(App& a_app)
	{
		if (!a_app.game.IsOpen()) {
			return;
		}
		const auto held = a_app.game.ReadKeys();
		for (int key = 0; key < kMapKeyCount; ++key) {
			if (held[key] != 0) {
				UseKey(a_app, key, held[key] / 1000.0f);
			}
		}
	}

	void Paint(App& a_app, HWND a_window)
	{
		RECT client{};
		GetClientRect(a_window, &client);
		const auto size = D2D1::SizeU(client.right, client.bottom);
		if (size.width == 0 || size.height == 0) {
			return;  // minimized
		}

		if (!a_app.target &&
			FAILED(a_app.d2d->CreateHwndRenderTarget(TargetProperties(),
				D2D1::HwndRenderTargetProperties(a_window, size), &a_app.target))) {
			return;  // try again next frame
		}

		const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - a_app.start;
		const auto state = CurrentState(a_app, elapsed.count());
		UseGameKeys(a_app);
		a_app.target->BeginDraw();
		a_app.view->Draw(*a_app.target.Get(), state, CurrentMarkers(a_app), GetDpiForWindow(a_window) / 96.0f);
		if (a_app.target->EndDraw() == D2DERR_RECREATE_TARGET) {
			a_app.view->ReleaseTargetResources();  // the graphics card was reset
			a_app.target.Reset();
		}
	}

	LRESULT CALLBACK WindowProc(HWND a_window, UINT a_message, WPARAM a_wparam, LPARAM a_lparam)
	{
		if (a_message == WM_NCCREATE) {
			const auto* create = reinterpret_cast<const CREATESTRUCTW*>(a_lparam);
			SetWindowLongPtrW(a_window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
		}
		auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(a_window, GWLP_USERDATA));
		if (!app) {
			return DefWindowProcW(a_window, a_message, a_wparam, a_lparam);
		}

		switch (a_message) {
		case WM_TIMER:
			if (app->game.GameHasExited()) {
				DestroyWindow(a_window);
				return 0;
			}
			InvalidateRect(a_window, nullptr, FALSE);
			return 0;
		case WM_PAINT:
			Paint(*app, a_window);
			ValidateRect(a_window, nullptr);
			return 0;
		case WM_SIZE:
			if (app->target) {
				app->target->Resize(D2D1::SizeU(LOWORD(a_lparam), HIWORD(a_lparam)));
			}
			return 0;
		case WM_DISPLAYCHANGE:  // a monitor was added, removed or resized
			if (!app->windowed) {
				if (const auto monitor = FindSecondMonitor()) {
					const auto& r = monitor->rect;
					SetWindowPos(a_window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
						SWP_NOZORDER | SWP_NOACTIVATE);
				} else {
					DestroyWindow(a_window);
				}
			}
			return 0;
		case WM_KEYDOWN:
			if (a_wparam == VK_ESCAPE) {
				DestroyWindow(a_window);
				return 0;
			}
			for (const auto [virtualKey, mapKey] : { std::pair{ VK_PRIOR, kZoomIn }, { VK_NEXT, kZoomOut }, { VK_UP, kMoveNorth },
					 { VK_DOWN, kMoveSouth }, { VK_LEFT, kMoveWest }, { VK_RIGHT, kMoveEast }, { VK_HOME, kFollowPlayer } }) {
				if (a_wparam == static_cast<WPARAM>(virtualKey)) {
					UseKey(*app, mapKey, 0.1f);  // Windows repeats this message while a key is down
				}
			}
			return 0;
		case WM_MOUSEWHEEL:
			UseKey(*app, kZoomIn, 0.2f * GET_WHEEL_DELTA_WPARAM(a_wparam) / WHEEL_DELTA);
			return 0;
		case WM_LBUTTONDOWN:
			SetCapture(a_window);  // keep following the mouse outside the window
			app->dragFrom = { GET_X_LPARAM(a_lparam), GET_Y_LPARAM(a_lparam) };
			return 0;
		case WM_MOUSEMOVE:
			if (GetCapture() == a_window) {
				const POINT to{ GET_X_LPARAM(a_lparam), GET_Y_LPARAM(a_lparam) };
				app->view->Control().Pan(static_cast<float>(app->dragFrom.x - to.x), static_cast<float>(to.y - app->dragFrom.y));
				app->dragFrom = to;
			}
			return 0;
		case WM_LBUTTONUP:
			ReleaseCapture();
			return 0;
		case WM_LBUTTONDBLCLK:
			app->view->Control().Follow();
			return 0;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		default:
			return DefWindowProcW(a_window, a_message, a_wparam, a_lparam);
		}
	}

	HRESULT SavePng(App& a_app, IWICBitmapSource* a_picture, const wchar_t* a_file)
	{
		ComPtr<IWICStream>            stream;
		ComPtr<IWICBitmapEncoder>     encoder;
		ComPtr<IWICBitmapFrameEncode> frame;

		HRESULT hr = a_app.wic->CreateStream(&stream);
		if (SUCCEEDED(hr)) hr = stream->InitializeFromFilename(a_file, GENERIC_WRITE);
		if (SUCCEEDED(hr)) hr = a_app.wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder);
		if (SUCCEEDED(hr)) hr = encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache);
		if (SUCCEEDED(hr)) hr = encoder->CreateNewFrame(&frame, nullptr);
		if (SUCCEEDED(hr)) hr = frame->Initialize(nullptr);
		if (SUCCEEDED(hr)) hr = frame->WriteSource(a_picture, nullptr);
		if (SUCCEEDED(hr)) hr = frame->Commit();
		if (SUCCEEDED(hr)) hr = encoder->Commit();
		return hr;
	}

	// Saves the whole terrain map of a worldspace, plus a .txt report next to it.
	int ExportMap(App& a_app, const std::wstring& a_world, const std::filesystem::path& a_file)
	{
		std::string world;
		for (const auto c : a_world) {
			world.push_back(static_cast<char>(c));  // editor IDs are plain ASCII
		}
		auto map = BuildTerrainMap(a_app.data, world);
		if (map.error.empty()) {
			ComPtr<IWICBitmap> bitmap;
			HRESULT hr = a_app.wic->CreateBitmapFromMemory(map.width, map.height, GUID_WICPixelFormat32bppBGRA,
				map.width * 4, static_cast<UINT>(map.bgra.size()), map.bgra.data(), &bitmap);
			if (SUCCEEDED(hr)) hr = SavePng(a_app, bitmap.Get(), a_file.c_str());
			if (FAILED(hr)) map.error = "the picture could not be saved";
		}
		auto report = a_file;
		std::ofstream(report.replace_extension(L".txt")) << map.report << (map.error.empty() ? "OK" : "ERROR: " + map.error) << "\n";
		return map.error.empty() ? 0 : 1;
	}

	// Draws one frame into a PNG file, without opening a window.
	HRESULT SaveSnapshot(App& a_app, const wchar_t* a_file)
	{
		constexpr UINT                width = 1920, height = 1080;
		ComPtr<IWICBitmap>            bitmap;
		ComPtr<ID2D1RenderTarget>     target;

		HRESULT hr = a_app.wic->CreateBitmap(width, height, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bitmap);
		if (SUCCEEDED(hr)) hr = a_app.d2d->CreateWicBitmapRenderTarget(bitmap.Get(), TargetProperties(), &target);
		if (FAILED(hr)) return hr;

		const auto state = CurrentState(a_app, 19.5);
		UseGameKeys(a_app);
		target->BeginDraw();
		a_app.view->Draw(*target.Get(), state, CurrentMarkers(a_app), 1.0f);  // starts loading the map
		a_app.view->WaitForTerrain();
		a_app.view->Draw(*target.Get(), state, CurrentMarkers(a_app), 1.0f);
		hr = target->EndDraw();
		a_app.view->ReleaseTargetResources();

		return SUCCEEDED(hr) ? SavePng(a_app, bitmap.Get(), a_file) : hr;
	}

	std::filesystem::path ExeFolder()
	{
		std::wstring path(32768, L'\0');
		path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
		return std::filesystem::path(path).parent_path();
	}

	struct Options
	{
		const wchar_t* snapshot{};     // --snapshot <file.png>
		const wchar_t* exportWorld{};  // --export-map <worldspace> <file.png>
		const wchar_t* exportFile{};
	};

	int Run(HINSTANCE a_instance, App& a_app, const Options& a_options)
	{
		if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, a_app.d2d.GetAddressOf())) ||
			FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&a_app.wic))) ||
			FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
				reinterpret_cast<IUnknown**>(a_app.dwrite.GetAddressOf())))) {
			MessageBoxW(nullptr, L"Could not start Direct2D.", kTitle, MB_ICONERROR);
			return 1;
		}
		a_app.view = std::make_unique<MapView>(ExeFolder() / L"maps", a_app.data, a_app.wic.Get(), a_app.dwrite.Get());

		if (a_options.exportFile) {
			return ExportMap(a_app, a_options.exportWorld, a_options.exportFile);
		}
		if (a_options.snapshot) {
			return SUCCEEDED(SaveSnapshot(a_app, a_options.snapshot)) ? 0 : 1;
		}

		// Default: fill the second monitor. With --window: a normal window, for testing.
		DWORD style = WS_OVERLAPPEDWINDOW;
		RECT  area{ 100, 100, 1060, 640 };
		if (!a_app.windowed) {
			const auto monitor = FindSecondMonitor();
			if (!monitor) {
				if (a_app.game.IsOpen()) {
					return 2;  // do not interrupt the game with a message
				}
				MessageBoxW(nullptr, L"No second monitor found.\n\nTo test on one monitor, start with --window.", kTitle, MB_ICONINFORMATION);
				return 2;
			}
			style = WS_POPUP;  // no title bar or border
			area = monitor->rect;
		}

		const WNDCLASSEXW windowClass{
			.cbSize = sizeof(windowClass),
			.style = CS_DBLCLKS,
			.lpfnWndProc = WindowProc,
			.hInstance = a_instance,
			.hCursor = LoadCursorW(nullptr, IDC_ARROW),
			.lpszClassName = L"SecondScreenMap"
		};
		RegisterClassExW(&windowClass);
		const HWND window = CreateWindowExW(WS_EX_APPWINDOW, windowClass.lpszClassName, kTitle, style,
			area.left, area.top, area.right - area.left, area.bottom - area.top, nullptr, nullptr, a_instance, &a_app);
		if (!window) {
			return 1;
		}
		ShowWindow(window, SW_SHOWNOACTIVATE);  // do not take the keyboard away from the game
		SetTimer(window, kFrameTimer, 33, nullptr);  // about 30 frames per second

		MSG message;
		while (GetMessageW(&message, nullptr, 0, 0) > 0) {
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}
		return 0;
	}
}

int WINAPI wWinMain(_In_ HINSTANCE a_instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int)
{
	// Get real pixel sizes on every monitor, instead of a blurry upscaled window.
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
		return 1;
	}

	int result = 0;
	{
		App     app;  // must be gone before CoUninitialize
		Options options;
		DWORD   gameProcessId = 0;

		// Installed as Data/SKSE/Plugins/SecondScreenMap/SecondScreenMapApp.exe
		if (const auto data = ExeFolder() / L".." / L".." / L".."; std::filesystem::exists(data / L"Skyrim.esm")) {
			app.data = data;
		}
		for (int i = 1; i < __argc; ++i) {
			const std::wstring_view arg = __wargv[i];
			if (arg == L"--window") {
				app.windowed = true;
			} else if (arg == L"--snapshot" && i + 1 < __argc) {
				options.snapshot = __wargv[++i];
			} else if (arg == L"--export-map" && i + 2 < __argc) {
				options.exportWorld = __wargv[++i];
				options.exportFile = __wargv[++i];
			} else if (arg == L"--data" && i + 1 < __argc) {
				app.data = __wargv[++i];
			} else if (arg == L"--game" && i + 1 < __argc) {
				gameProcessId = wcstoul(__wargv[++i], nullptr, 10);
			}
		}
		// Started by the plugin but unable to reach it: quit rather than show the demo.
		if (gameProcessId != 0 && !app.game.Open(gameProcessId)) {
			result = 3;
		} else {
			result = Run(a_instance, app, options);
		}
	}
	CoUninitialize();
	return result;
}
