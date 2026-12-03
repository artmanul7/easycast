// EasyCast handheld controls. GPL-2.0-or-later, like the Flycast UI.
#pragma once

#include "cfg/cfg.h"
#include "gui_util.h"
#include "oslib/i18n.h"
#include <algorithm>

namespace easycast_controls_help {

inline void draw()
{
	using i18n::T;
	ImGui::TextWrapped("%s", T("Quit: choose Exit from the game list, or hold Select and press Menu (F)."));
	ImGui::TextWrapped("%s", T("Brightness in game: Select + Up brightens. Select + Down dims."));
	ImGui::TextWrapped("%s", T("Swap the D-Pad and analog stick in Settings > Controls."));
	ImGui::TextWrapped("%s", T("Choose the top or bottom screen in Settings > Video."));
}

inline void showOnce()
{
	using i18n::T;
	static bool pending = !config::loadBool("easycast", "ControlsGuideSeen", false);
	const char *title = T("EasyCast controls");
	if (pending && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
	{
		ImGui::OpenPopup(title);
		pending = false;
	}
	if (!ImGui::IsPopupOpen(title))
		return;

	centerNextWindow();
	const float width = std::min(uiScaled(480.f), ImGui::GetIO().DisplaySize.x * .92f);
	ImGui::SetNextWindowSize(ImVec2(width, 0), ImGuiCond_Always);
	if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
	{
		draw();
		ImGui::Separator();
		if (ImGui::Button(T("OK"), ScaledVec2(90, 0)))
		{
			config::saveBool("easycast", "ControlsGuideSeen", true);
			ImGui::CloseCurrentPopup();
		}
		ImGui::SetItemDefaultFocus();
		ImGui::EndPopup();
	}
}

} // namespace easycast_controls_help
