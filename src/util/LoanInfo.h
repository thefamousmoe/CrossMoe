#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

// Display text for a borrowed book's due date. Enforcement stays in the
// content-protection open path; nothing here grants or extends access.
namespace loaninfo {

// "Due Jan 4" / "Due today" / "Expired"; with daysLeft, "Due Jan 4, 8 days
// left". Returns false (out left empty) for a book with no due date.
bool label(const std::string& bookPath, char* out, size_t len, bool daysLeft = false);

// When the loan ends, in epoch seconds; 0 for a book that is not on loan.
int64_t expiresAt(const std::string& bookPath);

// True once the loan has ended by the trusted clock. False when the clock is
// unavailable: opening the book then reports that itself.
bool expired(const std::string& bookPath);

// Outside the reader there is no open book: Home names the highlighted one
// here for the top status bar. Empty clears it.
void setStatusBarBook(const std::string& bookPath);
bool statusBarLabel(char* out, size_t len);

// Forget remembered due dates, e.g. after a loan was renewed or a book moved.
void reset();

}  // namespace loaninfo
