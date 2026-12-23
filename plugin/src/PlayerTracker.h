#pragma once

// Follows the player while the game runs and sends the position to the map app.
namespace PlayerTracker
{
	// Call once, after kDataLoaded.
	void Install();

	// Forget the last position. Call when another save is about to load.
	void Reset();
}
