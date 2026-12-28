#pragma once

// The reader's own corrections to a book's details. They live on the SD card
// under /.crosspoint/book_edits/, one small file per book path; the book itself
// is never rewritten. A renamed or moved book starts without them.

#include <string>
#include <utility>
#include <vector>

namespace library {

struct BookOverride {
  // Empty means "use what the book says".
  std::string title;
  std::string author;
  std::string series;
  std::string genre;
  std::string borrowedFrom;  // CrossMoe only: the book has no such field
  // Values of the fields added on the web Library page, by field name.
  std::vector<std::pair<std::string, std::string>> extra;

  std::string extraValue(const std::string& name) const;
  void setExtra(const std::string& name, const std::string& value);

  bool empty() const {
    return title.empty() && author.empty() && series.empty() && genre.empty() && borrowedFrom.empty() && extra.empty();
  }
};

// Longest value kept for one field, in bytes.
constexpr size_t MAX_OVERRIDE_BYTES = 120;

// Which fields the reader shows, and the ones the owner added.
struct CustomField {
  std::string name;
  bool hidden = false;
};

struct FieldConfig {
  // The title is always shown.
  bool hideAuthor = false;
  bool hideSeries = false;
  bool hideGenre = false;
  bool hideBorrowedFrom = true;
  std::vector<CustomField> custom;
};

constexpr size_t MAX_CUSTOM_FIELDS = 6;
constexpr size_t MAX_FIELD_NAME_BYTES = 40;

void loadFieldConfig(FieldConfig& out);
bool saveFieldConfig(const FieldConfig& config);

// Genres offered when editing: the common ones, then any typed in before.
void loadGenreChoices(std::vector<std::string>& out);

// False (and `out` cleared) when the book has no corrections.
bool loadBookOverride(const std::string& bookPath, BookOverride& out);

// Writes the corrections; an all-empty set removes the file. Control characters
// become spaces and long values are cut at a UTF-8 boundary.
bool saveBookOverride(const std::string& bookPath, const BookOverride& edit);

}  // namespace library
