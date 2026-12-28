#pragma once

#include <BookOverrides.h>

#include <string>
#include <vector>

namespace bookedits {

// Saves corrected book details and brings the Library index and recent books
// up to date with them.
bool apply(const std::string& bookPath, const library::BookOverride& edit);

// Sets one field on several books. `member` picks a built-in field; when it is
// null, `custom` names one of the added ones. Returns how many were saved.
int applyToMany(const std::vector<std::string>& bookPaths, std::string library::BookOverride::* member,
                const std::string& custom, const std::string& value);

}  // namespace bookedits
