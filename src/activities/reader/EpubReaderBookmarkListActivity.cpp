#include "EpubReaderBookmarkListActivity.h"

#include <Epub.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <strings.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <numeric>

#include "../util/KeyboardEntryActivity.h"
#include "CrossPointSettings.h"
#include "FilenameFontSystem.h"
#include "MappedInputManager.h"
#include "ReaderUtils.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"

namespace fui = freeink::ui;
namespace {
constexpr fui::ActionId ACTION_ROW = 1;
constexpr fui::ActionId ACTION_DELETE = 2;

const char* rowLabel(const Bookmark& bookmark) {
  if (bookmark.snippet[0] != '\0') return bookmark.snippet;
  return bookmark.chapterTitle[0] != '\0' ? bookmark.chapterTitle : tr(STR_UNKNOWN_CHAPTER);
}

// Page text often opens with a quote mark; sort by the first word instead.
const char* sortKey(const char* text) {
  while (*text) {
    const auto lead = static_cast<unsigned char>(*text);
    if (lead == 0xE2 && static_cast<unsigned char>(text[1]) == 0x80 && text[2]) {
      text += 3;  // U+2000..U+203F: curly quotes, dashes, ellipsis
    } else if (lead < 0x80 && !isalnum(lead)) {
      ++text;
    } else {
      break;
    }
  }
  return text;
}
}  // namespace

EpubReaderBookmarkListActivity::EpubReaderBookmarkListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                               std::shared_ptr<Epub> epub)
    : Activity("EpubReaderBookmarkList", renderer, mappedInput),
      bookmarks(BOOKMARKS.getBookmarks()),
      epub(std::move(epub)),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()) {}

void EpubReaderBookmarkListActivity::onEnter() {
  Activity::onEnter();
  {
    RenderLock lock(*this);
    filenameFontSystem.refreshIfLoaded(renderer);
  }
  selectedIndex = 0;
  topIndex = 0;
  visibleRows = 1;
  moving = false;
  pendingAction = MenuAction::None;
  applySort();
  uiReady = false;
  applySharedUiTheme(app, uiTarget);
  app.on(ACTION_ROW, &EpubReaderBookmarkListActivity::onRowEvent, this);
  app.on(ACTION_DELETE, &EpubReaderBookmarkListActivity::onDeleteEvent, this);
  app.setScreen(&EpubReaderBookmarkListActivity::listScreen, this);
  requestUpdate();
}

void EpubReaderBookmarkListActivity::onExit() {
  // Leaving mid-move (sleep, or Back held) is a cancel.
  if (moving) finishMove(false);
  Activity::onExit();
}

EpubReaderBookmarkListActivity::Sort EpubReaderBookmarkListActivity::currentSort() {
  return static_cast<Sort>(SETTINGS.bookmarkSortOrder);
}

size_t EpubReaderBookmarkListActivity::recordAt(const int row) const {
  if (rowOrder && rowOrderCount == bookmarks.size()) return rowOrder[row];
  return static_cast<size_t>(row);
}

void EpubReaderBookmarkListActivity::applySort() {
  rowOrder.reset();
  rowOrderCount = 0;
  const Sort sort = currentSort();
  const size_t count = bookmarks.size();
  if (sort == Sort::Custom || count < 2) return;
  // Two bytes a row (2 KB at the bookmark limit), so records are never copied
  // or reordered on disk just to view them another way.
  rowOrder = makeUniqueNoThrow<uint16_t[]>(count);
  if (!rowOrder) {
    LOG_ERR("BKL", "OOM: sorting %u bookmarks; showing custom order", static_cast<unsigned>(count));
    return;
  }
  rowOrderCount = count;
  std::iota(rowOrder.get(), rowOrder.get() + count, static_cast<uint16_t>(0));
  std::sort(rowOrder.get(), rowOrder.get() + count, [this, sort](const uint16_t a, const uint16_t b) {
    const Bookmark& left = bookmarks[a];
    const Bookmark& right = bookmarks[b];
    if (sort == Sort::BookOrder) {
      if (left.spineIndex != right.spineIndex) return left.spineIndex < right.spineIndex;
      if (left.progress != right.progress) return left.progress < right.progress;
    } else {
      const int compared = strcasecmp(sortKey(rowLabel(left)), sortKey(rowLabel(right)));
      if (compared != 0) return sort == Sort::AToZ ? compared < 0 : compared > 0;
    }
    return a < b;
  });
}

// Selects the row that shows this record and scrolls it into view.
void EpubReaderBookmarkListActivity::showRecord(const size_t record) {
  applySort();
  const int total = static_cast<int>(bookmarks.size());
  for (int row = 0; row < total; ++row) {
    if (recordAt(row) == record) {
      selectedIndex = row;
      break;
    }
  }
  topIndex = followListSelection(selectedIndex, topIndex, visibleRows, total);
  requestUpdate();
}

void EpubReaderBookmarkListActivity::setSort(const Sort sort) {
  if (bookmarks.empty()) return;
  const size_t record = recordAt(selectedIndex);
  if (sort != currentSort()) {
    SETTINGS.bookmarkSortOrder = static_cast<uint8_t>(sort);
    if (!SETTINGS.saveToFile()) LOG_ERR("BKL", "Cannot save bookmark sort");
  }
  showRecord(record);
}

void EpubReaderBookmarkListActivity::showOptionsMenu() {
  swipeDelete.close();
  if (bookmarks.empty() || selectedIndex < 0 || selectedIndex >= static_cast<int>(bookmarks.size())) return;
  const StrId sortNames[] = {StrId::STR_CUSTOM, StrId::STR_BOOK_ORDER, StrId::STR_SORT_A_TO_Z, StrId::STR_SORT_Z_TO_A};
  char sortLabel[64];
  snprintf(sortLabel, sizeof(sortLabel), "%s: %s", tr(STR_SORT), I18N.get(sortNames[SETTINGS.bookmarkSortOrder]));
  const char* options[] = {tr(STR_RENAME), tr(STR_MOVE), tr(STR_DELETE), sortLabel};
  confirmPopup.show(tr(STR_OPTIONS), options, 4, 0, [this](const int optionIndex) {
    constexpr MenuAction actions[] = {MenuAction::Rename, MenuAction::Move, MenuAction::Delete, MenuAction::ChooseSort};
    if (optionIndex >= 0 && optionIndex < 4) pendingAction = actions[optionIndex];
  });
  requestUpdate();
}

void EpubReaderBookmarkListActivity::runMenuAction() {
  const MenuAction action = pendingAction;
  pendingAction = MenuAction::None;
  switch (action) {
    case MenuAction::Rename:
      renameSelectedBookmark();
      break;
    case MenuAction::Move:
      startMove();
      break;
    case MenuAction::Delete:
      showBookmarkDeletePopup();
      break;
    case MenuAction::ChooseSort:
      showSortMenu();
      break;
    case MenuAction::None:
      break;
  }
}

void EpubReaderBookmarkListActivity::showSortMenu() {
  static constexpr Sort sorts[] = {Sort::BookOrder, Sort::Custom, Sort::AToZ, Sort::ZToA};
  const char* options[] = {tr(STR_BOOK_ORDER), tr(STR_CUSTOM), tr(STR_SORT_A_TO_Z), tr(STR_SORT_Z_TO_A)};
  int current = 0;
  for (int i = 0; i < 4; ++i)
    if (sorts[i] == currentSort()) current = i;
  confirmPopup.show(tr(STR_SORT), options, 4, current, [this](const int optionIndex) {
    if (optionIndex >= 0 && optionIndex < 4) setSort(sorts[optionIndex]);
  });
  requestUpdate();
}

void EpubReaderBookmarkListActivity::renameSelectedBookmark() {
  const size_t record = recordAt(selectedIndex);
  const Bookmark& bookmark = bookmarks[record];
  // Start empty for page text: erasing a whole passage with buttons is slow.
  const char* current = (bookmark.timestamp & BOOKMARK_FLAG_RENAMED) ? bookmark.snippet : "";
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_RENAME), current,
                                                           BOOKMARK_SNIPPET_MAX - 1, InputType::Text, 1);
  if (!keyboard) {
    LOG_ERR("BKL", "OOM: bookmark rename keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this, record](const ActivityResult& result) {
    if (result.isCancelled) return;
    const auto* input = std::get_if<KeyboardResult>(&result.data);
    if (!input) {
      LOG_ERR("BKL", "Rename returned an unexpected result");
      return;
    }
    RenderLock lock(*this);
    if (!BOOKMARKS.renameBookmark(record, input->text.c_str())) LOG_ERR("BKL", "Cannot save bookmark name");
    showRecord(record);
  });
}

void EpubReaderBookmarkListActivity::startMove() {
  // Only the custom order can be rearranged; its saved arrangement is kept.
  setSort(Sort::Custom);
  moving = true;
  moveOrigin = selectedIndex;
}

void EpubReaderBookmarkListActivity::moveSelectedTo(const int row) {
  if (!BOOKMARKS.moveBookmark(static_cast<size_t>(selectedIndex), static_cast<size_t>(row))) return;
  selectedIndex = row;
  topIndex = followListSelection(selectedIndex, topIndex, visibleRows, static_cast<int>(bookmarks.size()));
  requestUpdate();
}

void EpubReaderBookmarkListActivity::finishMove(const bool keep) {
  if (!keep) moveSelectedTo(moveOrigin);
  moving = false;
  BOOKMARKS.saveToFile();
  requestUpdate();
}

void EpubReaderBookmarkListActivity::handleMoveInput() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finishMove(false);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    finishMove(true);
    return;
  }
  const int total = static_cast<int>(bookmarks.size());
  buttonNavigator.onNextRelease([this, total] { moveSelectedTo(ButtonNavigator::nextIndex(selectedIndex, total)); });
  buttonNavigator.onPreviousRelease(
      [this, total] { moveSelectedTo(ButtonNavigator::previousIndex(selectedIndex, total)); });
  buttonNavigator.onNextContinuous(
      [this, total] { moveSelectedTo(ButtonNavigator::nextPageIndex(selectedIndex, total, visibleRows)); });
  buttonNavigator.onPreviousContinuous(
      [this, total] { moveSelectedTo(ButtonNavigator::previousPageIndex(selectedIndex, total, visibleRows)); });
}

void EpubReaderBookmarkListActivity::deleteSelectedBookmark() {
  if (bookmarks.empty() || selectedIndex < 0 || selectedIndex >= static_cast<int>(bookmarks.size())) return;
  if (!BOOKMARKS.removeBookmarkAt(recordAt(selectedIndex))) return;
  applySort();
  if (bookmarks.empty())
    selectedIndex = 0;
  else if (selectedIndex >= static_cast<int>(bookmarks.size()))
    selectedIndex = bookmarks.size() - 1;
  topIndex = followListSelection(selectedIndex, topIndex, visibleRows, static_cast<int>(bookmarks.size()));
  requestUpdate();
}

void EpubReaderBookmarkListActivity::showBookmarkDeletePopup() {
  swipeDelete.close();
  if (bookmarks.empty() || selectedIndex < 0 || selectedIndex >= static_cast<int>(bookmarks.size())) return;
  const char* options[] = {tr(STR_CANCEL), tr(STR_DELETE)};
  confirmPopup.show(tr(STR_CONFIRM_DELETE_BOOKMARK), options, 2, 0, [this](const int optionIndex) {
    if (optionIndex == 1) deleteSelectedBookmark();
    requestUpdate();
  });
  confirmPopup.setPrimaryOptionIndex(1);
  requestUpdate();
}

void EpubReaderBookmarkListActivity::selectBookmark() {
  if (bookmarks.empty() || selectedIndex < 0 || selectedIndex >= static_cast<int>(bookmarks.size())) return;
  const Bookmark& bookmark = bookmarks[recordAt(selectedIndex)];
  setResult(BookmarkResult{bookmark.spineIndex, bookmark.progress, bookmark.paragraphIndex});
  finish();
}

void EpubReaderBookmarkListActivity::onDeleteEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<EpubReaderBookmarkListActivity*>(user);
  if (self->moving || event.value < 0 || event.value != self->swipeDelete.index ||
      event.value >= static_cast<int>(self->bookmarks.size()))
    return;
  self->selectedIndex = event.value;
  self->app.clearTapFlash();
  self->showBookmarkDeletePopup();
}

void EpubReaderBookmarkListActivity::onRowEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<EpubReaderBookmarkListActivity*>(user);
  if (self->moving || event.value < 0 || event.value >= static_cast<int16_t>(self->bookmarks.size())) return;
  self->selectedIndex = event.value;
  if (event.longPress) {
    self->app.clearTapFlash();
    self->showOptionsMenu();
    return;
  }
  self->app.clearTapFlash();
  self->selectBookmark();
}

void EpubReaderBookmarkListActivity::loop() {
  if (finishForReaderDetourHold()) return;  // Back held: straight back to the reading page
  RenderLock lock(*this);
  if (confirmPopup.handleInput(mappedInput, [this] { requestUpdate(); })) {
    if (pendingAction != MenuAction::None) runMenuAction();
    return;
  }
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  if (moving) {
    if (TouchHeaderBackButton::wasTapped(mappedInput, header))
      finishMove(false);
    else
      handleMoveInput();
    return;
  }
  if (TouchHeaderBackButton::wasTapped(mappedInput, header) ||
      mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    ActivityResult result;
    result.isCancelled = true;
    setResult(std::move(result));
    finish();
    return;
  }
  if (!bookmarks.empty() && mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() >= ReaderUtils::DELETE_HOLD_MS) {
    showOptionsMenu();
    return;
  }
  if (uiReady) {
    MappedInputManager::SwipeDir direction = MappedInputManager::SwipeDir::None;
    int sx = 0, sy = 0, ex = 0, ey = 0;
    if (mappedInput.wasSwipeWithPoints(direction, sx, sy, ex, ey)) {
      const bool hadReveal = swipeDelete.index >= 0;
      const bool horizontal = swipeDelete.swipe(app, direction, sx, sy, ACTION_ROW);
      if (horizontal || hadReveal) requestUpdate();
      if (horizontal) return;
    }
    const fui::InputSnapshot snap = touchSnapshotFrom(mappedInput);
    if (snap.touchPressed || snap.touchReleased) {
      if (swipeDelete.dismissTap(app, snap, ACTION_DELETE)) {
        requestUpdate();
        return;
      }
      const auto event = app.route(snap);
      if (app.invalidated()) requestUpdate();
      if (event) return;
    }
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    selectBookmark();
    return;
  }
  const int total = static_cast<int>(bookmarks.size());
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    const int next = scrollListBy(topIndex, swipe == MappedInputManager::SwipeDir::Up ? visibleRows : -visibleRows,
                                  visibleRows, total);
    if (next != topIndex) {
      topIndex = next;
      requestUpdate();
    }
    return;
  }
  const auto move = [this, total](const int next) {
    swipeDelete.close();
    selectedIndex = next;
    topIndex = followListSelection(selectedIndex, topIndex, visibleRows, total);
    requestUpdate();
  };
  buttonNavigator.onNextRelease([this, total, &move] { move(ButtonNavigator::nextIndex(selectedIndex, total)); });
  buttonNavigator.onPreviousRelease(
      [this, total, &move] { move(ButtonNavigator::previousIndex(selectedIndex, total)); });
  buttonNavigator.onNextContinuous(
      [this, total, &move] { move(ButtonNavigator::nextPageIndex(selectedIndex, total, visibleRows)); });
  buttonNavigator.onPreviousContinuous(
      [this, total, &move] { move(ButtonNavigator::previousPageIndex(selectedIndex, total, visibleRows)); });
}

void EpubReaderBookmarkListActivity::provideRow(void* user, const uint16_t index, fui::ListItem& item) {
  auto* self = static_cast<EpubReaderBookmarkListActivity*>(user);
  if (index >= self->bookmarks.size()) return;
  const Bookmark& bookmark = self->bookmarks[self->recordAt(index)];
  // Whole-book percent when the book is loaded; otherwise the saved spot
  // within its chapter.
  const float shown =
      self->epub ? self->epub->calculateProgress(bookmark.spineIndex, bookmark.progress) : bookmark.progress;
  snprintf(self->rowProgress, sizeof(self->rowProgress), "%d%%", static_cast<int>(std::lround(shown * 100.0)));
  item.label = rowLabel(bookmark);
  if (bookmark.snippet[0] != '\0') {
    item.subtitle = bookmark.chapterTitle[0] != '\0' ? bookmark.chapterTitle : tr(STR_UNKNOWN_CHAPTER);
  }
  item.value = self->rowProgress;
  item.actionValue = static_cast<int16_t>(index);
}

void EpubReaderBookmarkListActivity::listScreen(UiApp::ScreenType& screen, void* user) {
  static_cast<EpubReaderBookmarkListActivity*>(user)->buildListScreen(screen);
}

void EpubReaderBookmarkListActivity::buildListScreen(UiApp::ScreenType& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  setUiContentMargin(screen, renderer,
                     fui::Insets{static_cast<int16_t>(TouchHeaderBackButton::contentTop(renderer, mappedInput, safe.y)),
                                 static_cast<int16_t>(renderer.getScreenWidth() - safe.x - safe.width),
                                 static_cast<int16_t>(renderer.getScreenHeight() - safe.y - safe.height),
                                 static_cast<int16_t>(safe.x)});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  if (bookmarks.empty()) {
    screen.centeredText(tr(STR_NO_BOOKMARKS), screen.theme().bodyText);
    return;
  }
  FilenameUiFontScope fonts(uiTarget, renderer);
  fui::ListProps props;
  props.rowProvider = &EpubReaderBookmarkListActivity::provideRow;
  props.rowProviderCtx = this;
  props.count = static_cast<uint16_t>(bookmarks.size());
  props.selectedIndex = static_cast<int16_t>(selectedIndex);
  const auto reveal = swipeDelete.reveal(ACTION_DELETE);
  props.reveal = &reveal;
  props.action = ACTION_ROW;
  props.inputMask = static_cast<uint16_t>(fui::InputTouch | fui::InputLongPress);
  props.valueInset = 8;
  const fui::Rect bounds = screen.body();
  const auto rows = configureUiList(props, screen.theme(), bounds, UiListRowType::WithSubtitle);
  visibleRows = rows > 0 ? rows : 1;
  topIndex = scrollListBy(topIndex, 0, visibleRows, static_cast<int>(bookmarks.size()));
  props.topIndex = static_cast<uint16_t>(topIndex);
  screen.list(props);
}

void EpubReaderBookmarkListActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  const char* title = moving ? tr(STR_MOVE) : tr(STR_BOOKMARKS);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, uiTarget, header, title, true);
  } else {
    GUI.drawHeader(renderer, header, title, nullptr, true);
  }
  uiReady = false;
  renderUiApp(app, uiTarget);
  uiReady = true;
  if (confirmPopup.processRender(renderer, mappedInput)) return;
  const auto back = moving ? MappedInputManager::Label(tr(STR_CANCEL)) : mappedInput.withBackArrow(tr(STR_BACK));
  const char* confirm = moving ? tr(STR_DONE) : (bookmarks.empty() ? "" : tr(STR_SELECT));
  const auto labels = mappedInput.mapLabels(back, confirm, tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  renderer.displayBuffer();
}
