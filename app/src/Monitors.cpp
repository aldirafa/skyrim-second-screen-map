#include "Monitors.h"

#include <vector>

namespace
{
	// Windows calls this once per monitor.
	BOOL CALLBACK Collect(HMONITOR a_monitor, HDC, LPRECT, LPARAM a_param)
	{
		MONITORINFO info{ .cbSize = sizeof(info) };
		if (GetMonitorInfoW(a_monitor, &info)) {
			auto& found = *reinterpret_cast<std::vector<MonitorArea>*>(a_param);
			found.push_back({ info.rcMonitor, (info.dwFlags & MONITORINFOF_PRIMARY) != 0 });
		}
		return TRUE;  // keep going
	}
}

std::optional<MonitorArea> FindSecondMonitor()
{
	std::vector<MonitorArea> monitors;
	EnumDisplayMonitors(nullptr, nullptr, Collect, reinterpret_cast<LPARAM>(&monitors));

	for (const auto& monitor : monitors) {
		if (!monitor.primary) {
			return monitor;
		}
	}
	return std::nullopt;
}
