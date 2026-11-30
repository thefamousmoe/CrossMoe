#pragma once

// "Detours" are screens opened from an open EPUB (bookmarks, chapters, Go to %,
// search, zoom, the reader menu). Holding Back on one of them closes it and
// takes the reader straight back to the reading page, including the page where
// a search or jump started. Holding Back while simply reading still runs the
// configured long-press action (Go Home by default).
namespace ReaderDetour {

// The EPUB reader marks itself open/closed so a hold on a screen opened from
// Home (for example the Saved Items bookmark list) keeps its normal meaning.
void setReaderOpen(bool open);
bool readerOpen();

void requestReturn();
bool returnRequested();
// Returns true once and clears the request.
bool takeReturnRequest();

}  // namespace ReaderDetour
