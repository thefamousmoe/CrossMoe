#pragma once

#include <BookOverrides.h>

#include <string>
#include <vector>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

// Edit Details for one book: every field with its whole value, wrapped, and the
// keyboard for the one picked.
class BookEditActivity final : public Activity {
 public:
  // `shown` holds what the Library currently shows for the book.
  BookEditActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string bookPath,
                   library::BookOverride shown);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  struct Row {
    std::string label;
    std::string value;
    // Built-in fields point into BookOverride; custom ones have no member.
    std::string library::BookOverride::* member = nullptr;
  };

  void editRow(int row);
  void pickGenre(int row);
  void typeValue(int row);
  void save(int row, const std::string& value);

  std::string bookPath;
  library::BookOverride shown;
  std::vector<Row> rows;
  ButtonNavigator buttonNavigator;
  int selected = 0;
  // First row on screen; render() moves it to keep the selection visible.
  int top = 0;
};
