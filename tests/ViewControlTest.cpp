#include "ViewControl.h"

#include <cstdio>

namespace
{
	int failures = 0;

	void Check(bool a_ok, const char* a_what)
	{
		std::printf("%s  %s\n", a_ok ? "ok  " : "FAIL", a_what);
		failures += !a_ok;
	}

	bool Near(float a_first, float a_second) { return std::abs(a_first - a_second) < 1.0f; }
}

int main()
{
	constexpr float         cell = 4096;
	const ViewControl::Area map{ -50 * cell, 50 * cell, -40 * cell, 40 * cell };
	ViewControl             control;
	const auto              update = [&](float a_x, float a_y) { return control.Update(a_x, a_y, map, 1920, 1080, 24); };

	auto view = update(1000, 2000);
	Check(Near(view.x, 1000) && Near(view.y, 2000) && Near(view.scale * 24 * cell, 1920), "starts on the player");
	view = update(-49 * cell, 0);
	Check(Near(view.x, -38 * cell), "stops at the edge of the map");

	update(0, 0);
	control.Pan(160, 0);  // two cells, at 80 pixels per cell
	Check(!control.IsFollowing(), "moving the map stops following");
	view = update(0, 0);
	Check(Near(view.x, 2 * cell), "moves by the right distance");
	view = update(5 * cell, 5 * cell);
	Check(Near(view.x, 2 * cell) && Near(view.y, 0), "stays there while the player walks");
	control.Pan(1e6f, 0);
	update(0, 0);
	control.Pan(-80, 0);
	Check(Near(update(0, 0).x, 37 * cell), "comes back from the edge at once");
	control.Follow();
	Check(control.IsFollowing() && Near(update(3 * cell, 0).x, 3 * cell), "returns to the player");

	control.Zoom(2);
	Check(Near(update(0, 0).scale * 12 * cell, 1920), "zooms in");
	control.Zoom(1e6f);
	Check(Near(update(0, 0).scale * 4 * cell, 1920), "stops zooming in");
	control.Zoom(1e-9f);
	view = update(9 * cell, 9 * cell);
	Check(view.scale * 80 * cell <= 1081 && view.scale * 80 * cell > 700 && Near(view.x, 0) && Near(view.y, 0), "all the way out shows the whole map");
	control.Zoom(2);
	Check(update(0, 0).scale > view.scale * 1.9f, "zooming back in reacts at once");
	return failures == 0 ? 0 : 1;
}
