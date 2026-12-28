#include "BookmarkSort.h"

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <strings.h>

#include <algorithm>
#include <cctype>
#include <numeric>

namespace {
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

namespace bookmarksort {

const char* rowLabel(const Bookmark& bookmark) {
  if (bookmark.snippet[0] != '\0') return bookmark.snippet;
  return bookmark.chapterTitle[0] != '\0' ? bookmark.chapterTitle : tr(STR_UNKNOWN_CHAPTER);
}

std::unique_ptr<uint16_t[]> makeRowOrder(const BookmarkRecords& bookmarks, const Sort sort) {
  const size_t count = bookmarks.size();
  if (sort == Sort::Custom || count < 2) return nullptr;
  // Two bytes a row (2 KB at the bookmark limit), so records are never copied
  // or reordered on disk just to view them another way.
  auto order = makeUniqueNoThrow<uint16_t[]>(count);
  if (!order) {
    LOG_ERR("BKS", "OOM: sorting %u bookmarks; showing custom order", static_cast<unsigned>(count));
    return nullptr;
  }
  uint16_t* const rows = order.get();
  std::iota(rows, rows + count, static_cast<uint16_t>(0));
  std::sort(rows, rows + count, [&bookmarks, sort](const uint16_t a, const uint16_t b) {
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
  return order;
}

}  // namespace bookmarksort
