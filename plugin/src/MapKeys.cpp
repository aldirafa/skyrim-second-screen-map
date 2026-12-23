#include "MapKeys.h"

#include "MapApp.h"
#include "SharedState.h"

namespace
{
	constexpr float kTap = 0.1f;  // seconds; so that a short press still does something visible

	struct Key
	{
		const wchar_t* setting;
		std::uint32_t  code;  // DirectInput scan code
		float          lastDuration{};
		double         total{};
	};

	// In the order of enum MapKey.
	Key keys[]{
		{ L"ZoomIn", RE::BSKeyboardDevice::Key::kPageUp },
		{ L"ZoomOut", RE::BSKeyboardDevice::Key::kPageDown },
		{ L"MoveNorth", RE::BSKeyboardDevice::Key::kUp },
		{ L"MoveSouth", RE::BSKeyboardDevice::Key::kDown },
		{ L"MoveWest", RE::BSKeyboardDevice::Key::kLeft },
		{ L"MoveEast", RE::BSKeyboardDevice::Key::kRight },
		{ L"FollowPlayer", RE::BSKeyboardDevice::Key::kHome }
	};
	static_assert(std::size(keys) == kMapKeyCount);

	// Menus, dialogue and the console use the same keys for themselves.
	bool IsPlaying()
	{
		auto* controls = RE::ControlMap::GetSingleton();
		if (!controls) {
			return false;
		}
		const auto& contexts = controls->GetRuntimeData().contextPriorityStack;
		return !contexts.empty() && contexts.back() == RE::UserEvents::INPUT_CONTEXT_ID::kGameplay;
	}

	class Listener : public RE::BSTEventSink<RE::InputEvent*>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
		{
			for (auto* event = a_events ? *a_events : nullptr; event; event = event->next) {
				const auto* button = event->GetDevice() == RE::INPUT_DEVICE::kKeyboard ? event->AsButtonEvent() : nullptr;
				if (!button || !button->IsPressed()) {
					continue;
				}
				for (auto& key : keys) {
					if (key.code != 0 && key.code == button->GetIDCode()) {
						const float duration = button->HeldDuration();
						if (IsPlaying()) {
							key.total += button->IsDown() ? kTap : (std::max)(0.0f, duration - key.lastDuration);
						}
						key.lastDuration = duration;
					}
				}
			}
			return RE::BSEventNotifyControl::kContinue;  // the game still gets the key
		}
	};
}

void MapKeys::Install()
{
	for (auto& key : keys) {
		key.code = MapApp::ReadSetting(L"Keys", key.setting, key.code);
	}
	static Listener listener;
	if (auto* devices = RE::BSInputDeviceManager::GetSingleton()) {
		devices->AddEventSink(&listener);
		SKSE::log::info("Map keys are on.");
	}
}

void MapKeys::Store(MapData& a_data)
{
	for (std::size_t i = 0; i < std::size(keys); ++i) {
		a_data.keyMilliseconds[i] = static_cast<std::uint32_t>(keys[i].total * 1000);
	}
}
