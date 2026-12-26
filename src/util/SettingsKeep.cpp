#include "SettingsKeep.h"

#include <Logging.h>
#include <PersistableStore.h>

#include <iterator>

#include "CrossPointSettings.h"

namespace {
constexpr char KEEP_FILE[] = "/.crosspoint/crossmoe-settings.json";

constexpr const char* OWN_KEYS[] = {"carouselSwapButtons",  "autoRotate",           "autoRotateDelay",
                                    "autoRotateLastOn",     "stayAwakeWhenPlugged", "bookmarkSortOrder"};
// These two number their actions differently from the other button settings.
constexpr const char* LONG_MENU_KEYS[] = {"longPressBackAction", "longPressMenuAction"};
constexpr const char* SHORTCUT_KEYS[] = {
    "shortPwrBtn",          "longPwrBtn",          "sideButtonChordAction",     "sideButtonUpShort",
    "sideButtonUpLong",     "sideButtonDownShort", "sideButtonDownLong",        "frontButtonLeftLong",
    "frontButtonRightLong", "homeButtonTapAction", "homeButtonDoubleTapAction", "homeButtonLongPressAction"};
constexpr char SLOTS_KEY[] = "quickActionSlots";

bool isOwnShortcut(const int value) {
  return value >= CrossPointSettings::ZOOM_IMAGE && value <= CrossPointSettings::VIEW_BOOKMARKS;
}

bool isOwnLongMenu(const int value) {
  return value >= CrossPointSettings::LONG_MENU_ZOOM_IMAGE && value <= CrossPointSettings::LONG_MENU_VIEW_BOOKMARKS;
}
}  // namespace

namespace SettingsKeep {

void save(const JsonDocument& settings) {
  JsonDocument keep;
  const auto copy = [&](const char* key) {
    if (!settings[key].isNull()) keep[key] = settings[key];
  };
  for (const char* key : OWN_KEYS) copy(key);
  for (const char* key : LONG_MENU_KEYS) copy(key);
  for (const char* key : SHORTCUT_KEYS) copy(key);
  copy(SLOTS_KEY);
  if (!PersistableStoreBase::writeDocToFileAtomic(KEEP_FILE, keep)) {
    LOG_ERR("CPS", "Could not save the CrossMoe settings copy");
  }
}

bool restore(JsonDocument& settings, const JsonDocument& defaults) {
  if (!PersistableStoreBase::recoverAtomicFile(KEEP_FILE)) return false;
  JsonDocument keep;
  if (!PersistableStoreBase::readDocFromFile(KEEP_FILE, keep)) return false;

  int restored = 0;
  for (const char* key : OWN_KEYS) {
    if (settings[key].isNull() && !keep[key].isNull()) {
      settings[key] = keep[key];
      ++restored;
    }
  }
  const auto restoreAction = [&](const char* key, bool (*isOwn)(int)) {
    const int kept = keep[key] | 0;
    if (!isOwn(kept)) return;
    if (!settings[key].isNull() && settings[key].as<int>() != defaults[key].as<int>()) return;
    settings[key] = kept;
    ++restored;
  };
  for (const char* key : LONG_MENU_KEYS) restoreAction(key, isOwnLongMenu);
  for (const char* key : SHORTCUT_KEYS) restoreAction(key, isOwnShortcut);
  // An action stock does not know leaves its Quick Actions slot empty.
  for (size_t i = 0; i < std::size(SETTINGS.quickActionSlots); ++i) {
    const int kept = keep[SLOTS_KEY][i] | 0;
    if (!isOwnShortcut(kept) || (settings[SLOTS_KEY][i] | 0) != CrossPointSettings::IGNORE) continue;
    settings[SLOTS_KEY][i] = kept;
    ++restored;
  }
  LOG_INF("CPS", "Restored %d CrossMoe settings after other firmware", restored);
  return true;
}

}  // namespace SettingsKeep
