#pragma once

#include <string>

#include "themes/BaseTheme.h"

class GfxRenderer;

// A due-date strip across a borrowed book's cover. Draws nothing otherwise.
namespace LoanBadge {
void draw(const GfxRenderer& renderer, const Rect& cover, const std::string& bookPath, bool atTop = false);
}
