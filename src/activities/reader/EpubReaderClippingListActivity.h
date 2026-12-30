#pragma once

#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>

#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include "ClippingStore.h"
#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "util/ButtonNavigator.h"

class EpubReaderClippingListActivity final : public Activity {
 public:
  // initialRecord selects that clipping's row on opening; -1 starts at the top.
  EpubReaderClippingListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, int initialRecord = -1);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  std::string detailText;
  std::vector<std::string> detailLines;
  ButtonNavigator buttonNavigator;
  enum class MenuAction : uint8_t { None, GoTo, Delete, ChooseSort };
  int initialRecord = -1;

  // Row in the list, which differs from the record index in book order.
  int selectedIndex = 0;
  // Record index for each row; null means rows follow record (date added) order.
  std::unique_ptr<uint16_t[]> rowOrder;
  size_t rowOrderCount = 0;
  bool byPosition = false;
  // Chosen in the menu; run from loop() because it may replace the popup.
  MenuAction pendingAction = MenuAction::None;
  OptionPopup popup;
  int detailPage = 0;
  int detailLayoutWidth = 0;
  int detailLinesPerPage = 0;
  bool longPressConfirmHandled = false;
  bool detailMode = false;
  bool initialListRender = true;
  using UiApp = freeink::ui::FreeInkApp<20, 4>;
  // Caps the rendered row window: the label buffers below are fixed size, so the
  // visible-row count from the theme geometry must never exceed them.
  static constexpr size_t CLIPPING_WINDOW_SIZE = 20;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  std::atomic<bool> uiReady{false};
  int visibleRows = 1;
  int topIndex = 0;
  std::vector<freeink::ui::ListItem> uiItems;
  std::array<std::string, CLIPPING_WINDOW_SIZE> uiLabels;

  static void listScreen(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildListScreen(UiApp::ScreenType& screen);
  int getDetailTextWidth() const;
  int getDetailLinesPerPage() const;
  int getDetailPageCount() const;
  void deleteSelectedClipping();
  void closeDetail();
  void jumpToSelectedClipping();
  void openSelectedDetail();
  void rebuildDetailLayoutIfNeeded();
  void showClippingActionMenu(bool ignoreInitialConfirmRelease);
  void renderDetail();

  size_t recordAt(int row) const;
  void applySort();
  void showRecord(size_t record);
  void setSortedByPosition(bool position);
  void showOptionsMenu();
  // Menu of the open clipping: Go To Clipping or Delete.
  void showDetailMenu();
  void runMenuAction();
  void showSortMenu();
  void showDeletePopup();
  // Opens the clipping before or after the one on screen, without going back to the list.
  void stepDetail(int delta);
};
