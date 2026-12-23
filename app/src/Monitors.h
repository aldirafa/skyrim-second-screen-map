#pragma once

#include <windows.h>

#include <optional>

struct MonitorArea
{
	RECT rect{};
	bool primary{};
};

// A monitor other than the main one, or nothing if there is only one.
std::optional<MonitorArea> FindSecondMonitor();
