#pragma once

#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>

#include <atomic>
#include <memory>
#include <vector>

#include "../Activity.h"
#include "BookmarkStore.h"
#include "components/OptionPopup.h"
#include "components/SwipeDeleteRow.h"
#include "util/ButtonNavigator.h"

class Epub;

class EpubReaderBookmarkListActivity final : public Activity {
 public:
  // epub, when given, lets rows show whole-book percentages instead of
  // how far each bookmark is into its chapter.
  EpubReaderBookmarkListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                 std::shared_ptr<Epub> epub = nullptr);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool isReaderActivity() const override { return true; }
  bool allowPowerAsConfirmInReaderMode() const override { return true; }

 private:
#ifdef SIMULATOR
  friend struct BookmarkListSmokeTest;
#endif
  // The store outlives this foreground screen; deletion updates this same vector.
  const BookmarkRecords& bookmarks;
  std::shared_ptr<Epub> epub;
  // SDK rowProvider consumes this buffer before requesting the next row.
  char rowProgress[16]{};
  // Values are persisted in CrossPointSettings::bookmarkSortOrder.
  enum class Sort : uint8_t { Custom = 0, BookOrder = 1, AToZ = 2, ZToA = 3 };
  enum class MenuAction : uint8_t { None, Rename, Move, Delete, ChooseSort };

  // Row in the list, which differs from the record index unless sort is Custom.
  int selectedIndex = 0;
  // Record index for each row; null means rows follow record order.
  std::unique_ptr<uint16_t[]> rowOrder;
  size_t rowOrderCount = 0;
  // Chosen in the menu; run from loop() because it may replace the popup.
  MenuAction pendingAction = MenuAction::None;
  bool moving = false;
  int moveOrigin = 0;
  ButtonNavigator buttonNavigator;
  OptionPopup confirmPopup;
  using UiApp = freeink::ui::FreeInkApp<20, 4>;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  SwipeDeleteRow swipeDelete;
  std::atomic<bool> uiReady{false};
  int visibleRows = 1;
  int topIndex = 0;

  static void provideRow(void* user, uint16_t index, freeink::ui::ListItem& item);
  static void listScreen(UiApp::ScreenType& screen, void* user);
  static void onDeleteEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildListScreen(UiApp::ScreenType& screen);
  void selectBookmark();

  static Sort currentSort();
  size_t recordAt(int row) const;
  void applySort();
  void showRecord(size_t record);
  void setSort(Sort sort);

  void showOptionsMenu();
  void runMenuAction();
  void showSortMenu();
  void renameSelectedBookmark();
  void startMove();
  void moveSelectedTo(int row);
  void finishMove(bool keep);
  void handleMoveInput();

  void deleteSelectedBookmark();
  void showBookmarkDeletePopup();
};
