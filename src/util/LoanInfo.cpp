#include "LoanInfo.h"

#include <BookKey.h>
#include <I18n.h>
#include <TrustedTime.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "CrossPointSettings.h"

namespace loaninfo {
namespace {

// Home redraws on every button press, and reading a key costs SD access plus
// an AES-GCM unwrap, so remember the last few answers. 0 = not a loan.
struct Entry {
  uint32_t hash = 0;
  int64_t expiresAt = 0;
};
std::array<Entry, 16> cache;
std::string statusBarBook;
size_t nextSlot = 0;

uint32_t hashPath(const std::string& path) {
  uint32_t hash = 2166136261u;
  for (const char c : path) hash = (hash ^ static_cast<uint8_t>(c)) * 16777619u;
  return hash ? hash : 1;
}

int64_t expiryFor(const std::string& path) {
  const uint32_t hash = hashPath(path);
  for (const Entry& entry : cache) {
    if (entry.hash == hash) return entry.expiresAt;
  }
  int64_t expiresAt = 0;
  if (bookkey::hasSidecar(path)) {
    uint8_t key[bookkey::MAX_KEY_LEN];
    if (bookkey::read(path, key, &expiresAt) == 0) expiresAt = 0;
    memset(key, 0, sizeof(key));
  }
  cache[nextSlot] = {hash, expiresAt};
  nextSlot = (nextSlot + 1) % cache.size();
  return expiresAt;
}

}  // namespace

void reset() { cache.fill({}); }

void setStatusBarBook(const std::string& bookPath) { statusBarBook = bookPath; }

bool statusBarLabel(char* out, const size_t len) { return label(statusBarBook, out, len); }

int64_t expiresAt(const std::string& bookPath) { return bookPath.empty() ? 0 : expiryFor(bookPath); }

bool expired(const std::string& bookPath) {
  if (bookPath.empty()) return false;
  const int64_t expiresAt = expiryFor(bookPath);
  const int64_t now = trustedtime::trustedNow();
  return expiresAt != 0 && now != 0 && now >= expiresAt;
}

bool label(const std::string& bookPath, char* out, const size_t len, const bool daysLeft) {
  if (!out || len == 0) return false;
  out[0] = '\0';
  if (bookPath.empty()) return false;
  const int64_t expiresAt = expiryFor(bookPath);
  if (expiresAt == 0) return false;

  const int64_t now = trustedtime::trustedNow();
  if (now != 0 && now >= expiresAt) {
    snprintf(out, len, "%s", tr(STR_LOAN_BADGE_EXPIRED));
    return true;
  }

  // Calendar days in the reader's time zone (48 quarter hours = UTC).
  const int64_t offset = (static_cast<int>(SETTINGS.clockUtcOffsetQ) - 48) * 15 * 60;
  const time_t localDue = static_cast<time_t>(expiresAt + offset);
  struct tm due = {};
  if (!gmtime_r(&localDue, &due)) return false;
  const int days = now == 0 ? -1 : static_cast<int>((expiresAt + offset) / 86400 - (now + offset) / 86400);
  if (days == 0) {
    snprintf(out, len, "%s", tr(STR_LOAN_DUE_TODAY));
    return true;
  }

  static constexpr StrId kMonths[] = {
      StrId::STR_MONTH_JAN_SHORT, StrId::STR_MONTH_FEB_SHORT, StrId::STR_MONTH_MAR_SHORT,
      StrId::STR_MONTH_APR_SHORT, StrId::STR_MONTH_MAY_SHORT, StrId::STR_MONTH_JUN_SHORT,
      StrId::STR_MONTH_JUL_SHORT, StrId::STR_MONTH_AUG_SHORT, StrId::STR_MONTH_SEP_SHORT,
      StrId::STR_MONTH_OCT_SHORT, StrId::STR_MONTH_NOV_SHORT, StrId::STR_MONTH_DEC_SHORT};
  char date[24];
  snprintf(date, sizeof(date), "%s %d", I18N.get(kMonths[due.tm_mon]), due.tm_mday);
  if (daysLeft && days == 1) {
    snprintf(out, len, tr(STR_LOAN_DUE_ONE_DAY_FORMAT), date);
  } else if (daysLeft && days > 1) {
    snprintf(out, len, tr(STR_LOAN_DUE_DAYS_FORMAT), date, days);
  } else {
    snprintf(out, len, tr(STR_LOAN_DUE_FORMAT), date);
  }
  return true;
}

}  // namespace loaninfo
