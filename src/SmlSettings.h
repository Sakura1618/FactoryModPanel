#pragma once

#include "Panel.h"

namespace SmlSettings {
struct Color { float r, g, b, a; };
bool Bind();
std::vector<std::pair<std::string, std::wstring>> List(void* worldContext);
bool Show(std::string_view mod, void* world, void* gameUI, Fmp::Rect bounds, Fmp::Point viewport, Color background);
void Hide();
bool Active();
bool Contains(Fmp::Point cursor);
bool MenuOpen(void* slate);
bool PopupActive(void* controller);
bool Suspend(bool popup); // Returns true when the editor resumes after a game popup.
}
