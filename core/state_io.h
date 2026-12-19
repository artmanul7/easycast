// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "types.h"
#include <atomic>

// A tracked save owns the caller's completion flag until its writer finishes.
// Only the dashboard uses this path and its flag has process lifetime.
enum class SaveResult { Failed, Writing, Saved };
void dc_saveTracked(int index, const u8 *png, u32 size, std::atomic<SaveResult> *result);
bool dc_loadChecked(int index, void (*beforeRestore)() = nullptr);
