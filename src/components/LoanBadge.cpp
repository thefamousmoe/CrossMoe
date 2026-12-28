#include "LoanBadge.h"

#include <GfxRenderer.h>

#include "CrossPointSettings.h"
#include "fontIds.h"
#include "util/LoanInfo.h"

namespace LoanBadge {

void draw(const GfxRenderer& renderer, const Rect& cover, const std::string& bookPath, const bool atTop) {
  char text[48];
  if (!SETTINGS.loanDueOnCovers && !loaninfo::expired(bookPath)) return;
  if (!loaninfo::label(bookPath, text, sizeof(text))) return;
  constexpr int kInset = 4;  // stays clear of the selection outline
  const int width = cover.width - kInset * 2;
  const int height = renderer.getLineHeight(SMALL_FONT_ID) + 4;
  if (width <= 0 || cover.height < height + kInset * 2) return;
  const int x = cover.x + kInset;
  const int y = atTop ? cover.y + kInset : cover.y + cover.height - kInset - height;
  renderer.fillRect(x, y, width, height, false);
  renderer.drawRect(x, y, width, height, true);
  const auto visible = renderer.truncatedText(SMALL_FONT_ID, text, width - 4, EpdFontFamily::BOLD);
  const int textWidth = renderer.getTextWidth(SMALL_FONT_ID, visible.c_str(), EpdFontFamily::BOLD);
  renderer.drawText(SMALL_FONT_ID, x + (width - textWidth) / 2, y + 2, visible.c_str(), true, EpdFontFamily::BOLD);
}

}  // namespace LoanBadge
