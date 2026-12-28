#include "BookOverrides.h"

#include <HalStorage.h>
#include <Logging.h>

#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <iterator>

#include "LibraryFormat.h"

namespace library {
namespace {

constexpr char EDIT_DIR[] = "/.crosspoint/book_edits";
constexpr char FIELDS_PATH[] = "/.crosspoint/book_edits/fields.txt";
// Values of removed fields are kept, so a field added again finds them.
constexpr size_t MAX_STORED_EXTRAS = 2 * MAX_CUSTOM_FIELDS;
constexpr size_t MAX_FILE_BYTES = 3072;
constexpr char GENRES_PATH[] = "/.crosspoint/book_edits/genres.txt";
constexpr size_t MAX_ADDED_GENRES = 20;
// Stored as typed into a book's genre, so they are not translated.
constexpr const char* COMMON_GENRES[] = {
    "Biography",       "Business",    "Children's",  "Classics",        "Comics",     "Crime",
    "Fantasy",         "Fiction",     "History",     "Historical Fiction",            "Horror",
    "Humor",           "Memoir",      "Mystery",     "Nonfiction",      "Poetry",     "Romance",
    "Science",         "Science Fiction",            "Self-Help",       "Thriller",   "Young Adult"};

std::string editPath(const std::string& bookPath) {
  char name[64];
  snprintf(name, sizeof(name), "%s/%016" PRIx64 ".txt", EDIT_DIR, clixPathHash(bookPath.data(), bookPath.size()));
  return name;
}

std::string clean(const std::string& value, const size_t limit = MAX_OVERRIDE_BYTES) {
  std::string out = value.substr(0, limit + 1);
  for (char& c : out) {
    if (static_cast<unsigned char>(c) < 32) c = ' ';
  }
  if (out.size() > limit) {
    size_t end = limit;
    while (end > 0 && (static_cast<unsigned char>(out[end]) & 0xC0) == 0x80) end--;
    out.resize(end);
  }
  const size_t first = out.find_first_not_of(' ');
  if (first == std::string::npos) return {};
  return out.substr(first, out.find_last_not_of(' ') - first + 1);
}

bool readText(const std::string& path, std::string& out) {
  out.clear();
  if (!Storage.exists(path.c_str())) return false;
  HalFile file;
  if (!Storage.openFileForRead("BOOK", path, file)) return false;
  char chunk[64];
  int got = 0;
  while (out.size() < MAX_FILE_BYTES && (got = file.read(chunk, sizeof(chunk))) > 0) out.append(chunk, got);
  file.close();
  return true;
}

bool writeText(const std::string& path, const std::string& text) {
  Storage.mkdir(EDIT_DIR);
  HalFile file;
  if (!Storage.openFileForWrite("BOOK", path, file)) {
    LOG_ERR("BOOK", "Cannot create book edit file: %s", path.c_str());
    return false;
  }
  const bool written = file.write(text.data(), text.size()) == text.size();
  file.close();
  if (!written) LOG_ERR("BOOK", "Cannot write book edit file: %s", path.c_str());
  return written;
}

void addedGenres(std::vector<std::string>& out) {
  std::string text;
  if (!readText(GENRES_PATH, text)) return;
  for (size_t start = 0; start < text.size();) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    if (end > start) out.push_back(text.substr(start, end - start));
    start = end + 1;
  }
}

// Remembers a genre that is not among the common ones; the oldest drops out.
void rememberGenre(const std::string& genre) {
  for (const char* common : COMMON_GENRES) {
    if (genre == common) return;
  }
  std::vector<std::string> added;
  added.reserve(MAX_ADDED_GENRES + 1);
  addedGenres(added);
  for (const auto& name : added) {
    if (name == genre) return;
  }
  added.push_back(genre);
  const size_t first = added.size() > MAX_ADDED_GENRES ? added.size() - MAX_ADDED_GENRES : 0;
  std::string text;
  for (size_t i = first; i < added.size(); i++) text += added[i] + '\n';
  writeText(GENRES_PATH, text);
}

}  // namespace

void loadGenreChoices(std::vector<std::string>& out) {
  out.clear();
  out.reserve(std::size(COMMON_GENRES) + MAX_ADDED_GENRES);
  for (const char* common : COMMON_GENRES) out.emplace_back(common);
  addedGenres(out);
}

bool loadBookOverride(const std::string& bookPath, BookOverride& out) {
  out = {};
  if (bookPath.empty()) return false;
  std::string text;
  if (!readText(editPath(bookPath), text)) return false;

  std::string* const fields[] = {&out.title, &out.author, &out.series, &out.genre, &out.borrowedFrom};
  size_t line = 0;
  for (size_t start = 0; start < text.size(); line++) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    const std::string value = text.substr(start, end - start);
    start = end + 1;
    if (line < 5) {
      *fields[line] = value;
      continue;
    }
    const size_t tab = value.find('\t');
    if (tab != std::string::npos && out.extra.size() < MAX_STORED_EXTRAS) {
      out.extra.emplace_back(value.substr(0, tab), value.substr(tab + 1));
    }
  }
  return !out.empty();
}

bool saveBookOverride(const std::string& bookPath, const BookOverride& edit) {
  const std::string path = editPath(bookPath);
  BookOverride value;
  value.title = clean(edit.title);
  value.author = clean(edit.author);
  value.series = clean(edit.series);
  value.genre = clean(edit.genre);
  value.borrowedFrom = clean(edit.borrowedFrom);
  for (const auto& [name, extra] : edit.extra) {
    const std::string key = clean(name, MAX_FIELD_NAME_BYTES);
    const std::string content = clean(extra);
    if (!key.empty() && !content.empty() && value.extra.size() < MAX_STORED_EXTRAS) {
      value.extra.emplace_back(key, content);
    }
  }
  if (!value.genre.empty()) rememberGenre(value.genre);
  if (value.empty()) return !Storage.exists(path.c_str()) || Storage.remove(path.c_str());

  std::string text = value.title + '\n' + value.author + '\n' + value.series + '\n' + value.genre + '\n' +
                     value.borrowedFrom + '\n';
  for (const auto& [name, extra] : value.extra) text += name + '\t' + extra + '\n';
  return writeText(path, text);
}

std::string BookOverride::extraValue(const std::string& name) const {
  for (const auto& [key, value] : extra) {
    if (key == name) return value;
  }
  return {};
}

void BookOverride::setExtra(const std::string& name, const std::string& value) {
  for (auto it = extra.begin(); it != extra.end(); ++it) {
    if (it->first != name) continue;
    if (value.empty()) {
      extra.erase(it);
    } else {
      it->second = value;
    }
    return;
  }
  if (!value.empty()) extra.emplace_back(name, value);
}

void loadFieldConfig(FieldConfig& out) {
  out = {};
  std::string text;
  if (!readText(FIELDS_PATH, text)) return;
  for (size_t start = 0; start < text.size();) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    const std::string line = text.substr(start, end - start);
    start = end + 1;
    const size_t tab = line.find('\t');
    if (tab == std::string::npos) continue;
    const std::string name = line.substr(0, tab);
    const bool hidden = line.substr(tab + 1) == "1";
    if (name == "@author") {
      out.hideAuthor = hidden;
    } else if (name == "@series") {
      out.hideSeries = hidden;
    } else if (name == "@genre") {
      out.hideGenre = hidden;
    } else if (name == "@borrowedFrom") {
      out.hideBorrowedFrom = hidden;
    } else if (!name.empty() && out.custom.size() < MAX_CUSTOM_FIELDS) {
      out.custom.push_back({name, hidden});
    }
  }
}

bool saveFieldConfig(const FieldConfig& config) {
  const auto line = [](const std::string& name, const bool hidden) { return name + (hidden ? "\t1\n" : "\t0\n"); };
  std::string text = line("@author", config.hideAuthor) + line("@series", config.hideSeries) +
                     line("@genre", config.hideGenre) + line("@borrowedFrom", config.hideBorrowedFrom);
  size_t count = 0;
  for (const auto& field : config.custom) {
    std::string name = clean(field.name, MAX_FIELD_NAME_BYTES);
    if (name.empty() || name[0] == '@' || count >= MAX_CUSTOM_FIELDS) continue;
    text += line(name, field.hidden);
    count++;
  }
  return writeText(FIELDS_PATH, text);
}

}  // namespace library
