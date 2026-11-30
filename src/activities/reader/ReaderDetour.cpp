#include "ReaderDetour.h"

namespace {
// Main-loop only: set and read from activity loop() calls.
bool readerIsOpen = false;
bool returnPending = false;
}  // namespace

namespace ReaderDetour {

void setReaderOpen(const bool open) {
  readerIsOpen = open;
  if (!open) returnPending = false;
}

bool readerOpen() { return readerIsOpen; }

void requestReturn() { returnPending = true; }

bool returnRequested() { return returnPending; }

bool takeReturnRequest() {
  const bool pending = returnPending;
  returnPending = false;
  return pending;
}

}  // namespace ReaderDetour
