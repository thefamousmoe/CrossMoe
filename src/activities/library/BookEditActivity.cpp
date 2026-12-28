#include "BookEditActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>

#include "activities/util/KeyboardEntryActivity.h"
#include "activities/util/OptionSelectionActivity.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/BookEdits.h"

namespace {
constexpr int MAX_VALUE_LINES = 4;
constexpr int ROW_PADDING = 6;
}  // namespace

BookEditActivity::BookEditActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string bookPath,
                                   library::BookOverride shown)
    : Activity("BookEdit", renderer, mappedInput), bookPath(std::move(bookPath)), shown(std::move(shown)) {}

void BookEditActivity::onEnter() {
  Activity::onEnter();
  library::FieldConfig fields;
  library::loadFieldConfig(fields);
  rows.clear();
  rows.reserve(5 + fields.custom.size());
  const auto addBuiltIn = [this](const char* label, std::string library::BookOverride::* member) {
    rows.push_back({label, shown.*member, member});
  };
  addBuiltIn(tr(STR_TITLE), &library::BookOverride::title);
  if (!fields.hideAuthor) addBuiltIn(tr(STR_BOOK_AUTHOR), &library::BookOverride::author);
  if (!fields.hideSeries) addBuiltIn(tr(STR_LIBRARY_SERIES), &library::BookOverride::series);
  if (!fields.hideGenre) addBuiltIn(tr(STR_LIBRARY_GENRE), &library::BookOverride::genre);
  if (!fields.hideBorrowedFrom) addBuiltIn(tr(STR_BOOK_BORROWED_FROM), &library::BookOverride::borrowedFrom);
  for (const auto& field : fields.custom) {
    if (!field.hidden) rows.push_back({field.name, shown.extraValue(field.name), nullptr});
  }
  selected = 0;
  top = 0;
  requestUpdate();
}

void BookEditActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    editRow(selected);
    return;
  }
  const int count = static_cast<int>(rows.size());
  buttonNavigator.onNextRelease([this, count] {
    selected = ButtonNavigator::nextIndex(selected, count);
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this, count] {
    selected = ButtonNavigator::previousIndex(selected, count);
    requestUpdate();
  });
}

void BookEditActivity::editRow(const int row) {
  if (row < 0 || row >= static_cast<int>(rows.size())) return;
  if (rows[row].member == &library::BookOverride::genre) {
    pickGenre(row);
  } else {
    typeValue(row);
  }
}

// The list ends with Add New and, to undo a correction, the book's own genre.
void BookEditActivity::pickGenre(const int row) {
  std::vector<std::string> options;
  library::loadGenreChoices(options);
  const int genres = static_cast<int>(options.size());
  const auto found = std::find(options.begin(), options.end(), rows[row].value);
  const int current = found == options.end() ? genres : static_cast<int>(found - options.begin());
  options.emplace_back(tr(STR_BOOK_GENRE_ADD));
  options.emplace_back(tr(STR_BOOK_GENRE_OWN));
  auto picker = makeUniqueNoThrow<OptionSelectionActivity>(renderer, mappedInput, "BookGenre",
                                                           StrId::STR_LIBRARY_GENRE, std::move(options),
                                                           static_cast<uint8_t>(current));
  if (!picker) {
    LOG_ERR("EDIT", "OOM: genre list");
    return;
  }
  startActivityForResult(std::move(picker), [this, row, genres](const ActivityResult& result) {
    const auto* picked = std::get_if<OptionSelectionResult>(&result.data);
    if (!result.isCancelled && picked) {
      if (picked->index < genres) {
        std::vector<std::string> choices;
        library::loadGenreChoices(choices);
        if (picked->index < choices.size()) save(row, choices[picked->index]);
      } else if (picked->index == genres) {
        typeValue(row);
      } else {
        save(row, std::string());
      }
    }
    requestUpdate();
  });
}

void BookEditActivity::typeValue(const int row) {
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, rows[row].label.c_str(),
                                                           rows[row].value, library::MAX_OVERRIDE_BYTES,
                                                           InputType::Text);
  if (!keyboard) {
    LOG_ERR("EDIT", "OOM: keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this, row](const ActivityResult& result) {
    const auto* text = std::get_if<KeyboardResult>(&result.data);
    if (!result.isCancelled && text && text->text != rows[row].value) save(row, text->text);
    requestUpdate();
  });
}

void BookEditActivity::save(const int row, const std::string& value) {
  library::BookOverride saved;
  library::loadBookOverride(bookPath, saved);
  if (rows[row].member) {
    saved.*(rows[row].member) = value;  // empty goes back to the book's own
  } else {
    saved.setExtra(rows[row].label, value);
  }
  if (bookedits::apply(bookPath, saved)) rows[row].value = value;
}

void BookEditActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect header = TouchHeaderBackButton::headerRect(
      renderer, mappedInput, Rect{0, 0, renderer.getScreenWidth(), renderer.getScreenHeight()});
  GUI.drawHeader(renderer, header, tr(STR_BOOK_EDIT_DETAILS));

  const int margin = metrics.contentSidePadding;
  const int width = renderer.getScreenWidth() - margin * 2;
  const int firstY = header.y + header.height + metrics.verticalSpacing;
  const int lastY = renderer.getScreenHeight() - metrics.buttonHintsHeight - metrics.verticalSpacing;
  const int labelHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);

  const auto linesFor = [&](const Row& row) {
    if (row.value.empty()) return std::vector<std::string>{"-"};
    return renderer.wrappedText(UI_12_FONT_ID, row.value.c_str(), width - ROW_PADDING * 2, MAX_VALUE_LINES);
  };
  const auto heightFor = [&](const Row& row) {
    return labelHeight + static_cast<int>(linesFor(row).size()) * lineHeight + ROW_PADDING * 2;
  };

  const int count = static_cast<int>(rows.size());
  top = std::clamp(top, 0, selected);
  // Scroll down until the selected row fits.
  while (top < selected) {
    int used = 0;
    for (int i = top; i <= selected; i++) used += heightFor(rows[i]);
    if (used <= lastY - firstY) break;
    top++;
  }

  int y = firstY;
  for (int i = top; i < count; i++) {
    const auto lines = linesFor(rows[i]);
    const int height = labelHeight + static_cast<int>(lines.size()) * lineHeight + ROW_PADDING * 2;
    if (y + height > lastY) break;
    if (i == selected) renderer.drawRoundedRect(margin, y, width, height, 2, 6, true);
    renderer.drawText(UI_10_FONT_ID, margin + ROW_PADDING, y + ROW_PADDING, rows[i].label.c_str(), true,
                      EpdFontFamily::BOLD);
    int lineY = y + ROW_PADDING + labelHeight;
    for (const auto& line : lines) {
      renderer.drawText(UI_12_FONT_ID, margin + ROW_PADDING, lineY, line.c_str(), true);
      lineY += lineHeight;
    }
    y += height;
  }

  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
