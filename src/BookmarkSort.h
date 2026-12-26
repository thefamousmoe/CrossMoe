#pragma once

#include <cstdint>
#include <memory>

#include "BookmarkStore.h"

// The one ordering of a book's bookmarks, shared by View Bookmarks on the reader
// and the web Bookmarks page so the two cannot drift apart.
namespace bookmarksort {

// Values are persisted in CrossPointSettings::bookmarkSortOrder.
enum class Sort : uint8_t { Custom = 0, BookOrder = 1, AToZ = 2, ZToA = 3 };

// What a row is called, and so what A to Z sorts by.
const char* rowLabel(const Bookmark& bookmark);

// Record index for each row. Null when rows follow record order: Custom, fewer
// than two bookmarks, or out of memory.
std::unique_ptr<uint16_t[]> makeRowOrder(const BookmarkRecords& bookmarks, Sort sort);

}  // namespace bookmarksort
