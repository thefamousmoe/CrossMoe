#include "BookEdits.h"

#include <LibraryBuilder.h>
#include <Logging.h>

#include "RecentBooksStore.h"

namespace bookedits {

namespace {

void refreshRecent(const std::string& bookPath) {
  for (const RecentBook& book : RECENT_BOOKS.getBooks()) {
    if (book.path != bookPath) continue;
    // updateBook lays the new corrections over what it is given.
    const RecentBook copy = book;
    if (!RECENT_BOOKS.updateBook(copy.path, copy.title, copy.author, copy.coverBmpPath, copy.coverState)) {
      LOG_ERR("BOOK", "Cannot update the recent entry: %s", bookPath.c_str());
    }
    return;
  }
}

}  // namespace

bool apply(const std::string& bookPath, const library::BookOverride& edit) {
  if (!library::saveBookOverride(bookPath, edit)) return false;
  library::invalidateLibraryIndex();
  refreshRecent(bookPath);
  return true;
}

int applyToMany(const std::vector<std::string>& bookPaths, std::string library::BookOverride::* member,
                const std::string& custom, const std::string& value) {
  int saved = 0;
  for (const auto& path : bookPaths) {
    library::BookOverride edit;
    library::loadBookOverride(path, edit);
    if (member) {
      edit.*member = value;
    } else {
      edit.setExtra(custom, value);
    }
    if (!library::saveBookOverride(path, edit)) continue;
    saved++;
    refreshRecent(path);
  }
  if (saved > 0) library::invalidateLibraryIndex();
  return saved;
}

}  // namespace bookedits
