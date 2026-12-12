// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#if defined(__linux__) && !defined(__ANDROID__) && !defined(LIBRETRO)
#include <atomic>
namespace easycast_fast {
// Direct DRM flips only at vblank. During acceleration send every second
// eligible screen draw to the renderer, keeping all render-to-texture work.
// The UI owns input. Only the emulation thread advances the cadence.
inline std::atomic<bool> enabled{false};
inline bool skipScreenDraw(bool renderToTexture, bool emulateFramebuffer)
{
	static thread_local bool skipNext = false;
	if (!enabled.load(std::memory_order_relaxed)) {
		skipNext = false;
		return false;
	}
	if (renderToTexture || emulateFramebuffer)
		return false;
	bool skip = skipNext;
	skipNext = !skipNext;
	return skip;
}
}
#endif
