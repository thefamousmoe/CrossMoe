# CrossMoe changelog

CrossMoe is a fork of [CrossInk](https://github.com/uxjulia/CrossInk), which builds on [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader). It is built and tested on the Xteink X3. The X4 uses the same firmware file but is untested.

*The X3 screens here are illustrations drawn from the firmware's layout, fonts and logo, not photos. The web pictures are the real web page filled with made-up books and bookmarks.*

## New in 1.4.0-rc.3 (release candidate)

**Clippings**
- An open clipping has a Menu button with Go To Clipping and Delete, and Back brings you back to the list.
- Sort the list by place in the book, and step to the next or previous clipping with the side buttons.
- View Clippings can go in Quick Actions or on a button.

**Library and File Transfer**
- Hold Select on a book to select several, then change a field, mark them finished or delete them.
- File Transfer Default (Settings > System) goes straight to Wi-Fi, Calibre or hotspot.

**Fixed**
- Fetching a book sent from Common Stacks no longer runs out of memory.

## New in 1.4.0-rc.1 (release candidate)

**Borrowed books** (needs the Protected Content plugin)
- The due date shows on Home, in the Library and in the reader menu.
- An expired loan can be removed from the reader in one step. This does not return it early: do that in the Libby app.

**Library**
- Edit a book's title, author, series and genre, or add your own fields. The book file is not changed.
- Filter by author, genre, file type or loan, sort by due date, and change several books at once.
- Search and Menu can move to the side buttons, so the front buttons go up and down.

**On the web**
- A new Library page at `crosspoint.local/library`.

<img src="images/web-library.png" width="600" alt="The web Library page with made-up books">

- **Update Firmware** on the File Manager page sends a `.bin` to the reader, which asks you to confirm before installing it.

## What CrossMoe adds to CrossInk

**Reading**
- **Zoom Image:** open a picture at 2x, 3x or 4x and move around it, for maps and diagrams.
- **Search Book:** pick a word on the page or type one, then step through every match.
- **Auto-Rotate:** the page follows how you hold the reader (needs a motion sensor, as on the X3).
- **Back to your page:** after a jump, Back returns to where you were. Hold Back on a detour to go straight there.
- **Black and white pictures by default**, so page turns and menus over them do not blink.

**Bookmarks**
- Rename, Move, Delete and Sort on the reader, with each book keeping its own sort.
- A web page at `crosspoint.local/bookmarks` that does the same, with a page preview.
- How far into the whole book each bookmark is.
- View Bookmarks as a Quick Action or button press.

**Device**
- **Stay Awake When Plugged In.**
- **Swap Side and Front Buttons** on the Lyra Carousel home screen.
- A shorter Power hold: 0.3 seconds instead of 0.4.
- Zoom Image, Search Book, Auto-Rotate on/off and View Bookmarks can go in Quick Actions or on a button.
- Its own logo on the boot screen, sleep screen and web portal.
- Check for Update installs CrossMoe releases.

**Fixes**
- A bookmark on the last page of a chapter no longer opens one page early.
- Saving Settings on the web page no longer reboots the X3.
- The boot logo and sleep pictures no longer show through Home (X3), and going to sleep from Home is quicker.

Sync on Sleep first came to CrossMoe from CrossInk's development branch. It is now part of CrossInk itself.

---

## 1.3.0 - 2026-12-26

Now based on [CrossInk 2.1.0](https://github.com/uxjulia/CrossInk/releases/tag/v2.1.0), with its Dark Mode schedule, WPM in the status bar, Set as Default Reader Settings and more.

### A new look

| Starting up | Asleep |
| :---: | :---: |
| <img src="images/boot.png" width="264" alt="Boot screen with the CrossMoe logo"> | <img src="images/sleep.png" width="264" alt="Sleep screen with the CrossMoe logo"> |

Custom boot and sleep images still replace these.

### Organize your bookmarks

Hold **Select** on a bookmark to Rename, Move, Delete or Sort. Sort by Book order, Custom, A–Z or Z–A. Names and order stay on the reader and are not synced.

| Your bookmarks | Options | Sort | Move |
| :---: | :---: | :---: | :---: |
| <img src="images/bookmarks.png" width="200" alt="Bookmark list"> | <img src="images/bookmark-options.png" width="200" alt="Options menu"> | <img src="images/bookmark-sort.png" width="200" alt="Sort menu"> | <img src="images/bookmark-move.png" width="200" alt="Moving a bookmark"> |

### Bookmarks in your web browser

The new page at `crosspoint.local/bookmarks` can rename, move, sort and delete, and shares each book's sort and order with the reader. **Preview** shows the bookmarked page without downloading the book. When it can't pick out the page for certain, it says why.

<img src="images/web-preview.png" width="560" alt="Web Bookmarks page showing a page preview">

<img src="images/web-move.png" width="560" alt="Web Bookmarks page moving a bookmark">

### Also

- New: **type your own search** in Search Book, as well as picking a word on the page.
- New: Dark Mode, Refresh Frequency and Sunlight Fading Fix on the reader menu.
- New: your button setup is kept across a visit to regular CrossInk.
- Pictures are black and white by default. For gray, set Images to Display.
- Quicker first-time preparation of custom sleep pictures.
- Fixed: a bookmark on the last page of a chapter, such as a map, opening one page early.
- Fixed: the boot logo or a sleep wallpaper showing through Home after a restart or wake (X3).
- Fixed: slow "Sleeping" from Home with custom sleep pictures, and Home's covers showing faintly behind them.
- Fixed: speckle and faint old text after sleeping on or waking from the moon screen (X3).
- Fixed: an empty box in place of the cover with Swap Side and Front Buttons on.

### Before you update

- Each book is prepared again the first time you open it.
- Your reading stats carry over. If you go back to 1.2.2, a book's stats may not show anything read since the update.

---

## 1.2.2 - 2026-12-21

- New: **Swap Side and Front Buttons** (Settings > Display, Lyra Carousel). The side buttons move through your books and the front Left/Right buttons through the icons. Off by default.

## 1.2.1 - 2026-11-29

Released as part of 1.2.2.

- New: **hold Back** on a detour to go straight back to the page you were reading.
- The bookmark list shows how far into the whole book each bookmark is.
- A shorter Power hold, and finer movement in Zoom Image.
- Fixed: saving Settings on the web page rebooting the X3, and Back sometimes leaving the book while it was still loading.

<img src="images/bookmarks-percent.png" width="264" alt="Bookmark list with whole-book percentages">

## 1.2.0 - 2026-11-28

- New: **Sync on Sleep**, adapted from CrossInk's development branch (CrossPoint #4531).
- New: after jumping to a chapter, bookmark or percentage, **Back** returns to where you were.
- New: **View Bookmarks** as a Quick Action or button press.
- Zoom Image keeps its copies of a picture, so opening it again is quicker.

## 1.1.0 - 2026-11-27

- New: switch **Auto-Rotate** on and off from Quick Actions or a button.
- Search Book keeps your place in the status bar, shows the match number, and Back returns to the results.
- Fixed: Auto-Rotate turning the wrong way after being switched back on.

<img src="images/search-match.png" width="264" alt="A search match boxed on the page">

## 1.0.1 - 2026-11-26

- Fixed: Check for Update offering stock CrossInk, which would replace CrossMoe.

## 1.0.0 - 2026-11-26

First release, based on CrossInk 2.0.0.

- New: **Zoom Image**, **Search Book**, **Auto-Rotate** and **Stay Awake When Plugged In**.
- Fixed: Adobe DRM activation failing on X3/X4. CrossInk 2.1.0 also includes a fix for this.

| Zoom Image | Search Book |
| :---: | :---: |
| <img src="images/zoom-image.png" width="264" alt="A map zoomed to 2x"> | <img src="images/search-results.png" width="264" alt="Search results for a word"> |
