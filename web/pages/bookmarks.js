// Matches the reader's limit: 63 bytes of UTF-8 per name.
const MAX_NAME_BYTES = 63;

function element(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

function showEmpty(container, text) {
  container.replaceChildren(element('p', 'empty', text));
}

async function getJson(url) {
  const response = await fetch(url);
  if (!response.ok) throw new Error(await response.text());
  return response.json();
}

function bookQuery(book) {
  return 'type=' + encodeURIComponent(book.type) + '&path=' + encodeURIComponent(book.path);
}

async function loadBookmarks(book, container) {
  showEmpty(container, 'Loading...');
  try {
    const bookmarks = await getJson('/api/bookmarks/list?' + bookQuery(book));
    container.replaceChildren();
    for (const bookmark of bookmarks) container.appendChild(bookmarkRow(book, bookmark, container));
  } catch (error) {
    showEmpty(container, 'Could not load: ' + error.message);
  }
}

function bookmarkRow(book, bookmark, container) {
  const row = element('div', 'row bookmark');
  const info = element('div', 'row-info');
  info.appendChild(element('div', '', bookmark.text || bookmark.chapter || 'Unknown chapter'));
  if (bookmark.text && bookmark.chapter) info.appendChild(element('span', 'family-meta', bookmark.chapter));
  const rename = element('button', 'btn', 'Rename');
  rename.addEventListener('click', () => editRow(book, bookmark, row, container));
  row.append(info, rename);
  return row;
}

function editRow(book, bookmark, row, container) {
  const input = element('input');
  input.type = 'text';
  input.value = bookmark.renamed ? bookmark.text : '';
  input.placeholder = 'Name this bookmark';
  const save = element('button', 'btn', 'Save');
  const cancel = element('button', 'btn', 'Cancel');
  const submit = async () => {
    const name = input.value.trim();
    if (!name) return showWebToast('Type a name first', true);
    if (new TextEncoder().encode(name).length > MAX_NAME_BYTES) return showWebToast('That name is too long', true);
    save.disabled = true;
    try {
      const response = await fetch('/api/bookmarks/rename', {
        method: 'POST',
        headers: {'Content-Type': 'application/json'},
        body: JSON.stringify({
          path: book.path, type: book.type, index: bookmark.index,
          spine: bookmark.spine, position: bookmark.position, name: name
        })
      });
      if (!response.ok) throw new Error(await response.text());
      showWebToast('Saved');
      await loadBookmarks(book, container);
    } catch (error) {
      save.disabled = false;
      showWebToast('Could not rename: ' + error.message, true);
    }
  };
  save.addEventListener('click', submit);
  cancel.addEventListener('click', () => row.replaceWith(bookmarkRow(book, bookmark, container)));
  input.addEventListener('keydown', event => {
    if (event.key === 'Enter') submit();
    if (event.key === 'Escape') cancel.click();
  });
  row.replaceChildren(input, save, cancel);
  input.focus();
}

async function loadBooks() {
  const container = document.getElementById('books');
  try {
    const books = await getJson('/api/bookmarks');
    const seen = new Set();
    container.replaceChildren();
    for (const book of books) {
      const key = bookQuery(book);
      if (seen.has(key)) continue;
      seen.add(key);
      const block = element('div', 'book');
      const head = element('div', 'row');
      const info = element('div', 'row-info');
      info.appendChild(element('div', '', book.title || book.path));
      info.appendChild(element('span', 'family-meta', book.count + (book.count === 1 ? ' bookmark' : ' bookmarks')));
      const list = element('div');
      const show = element('button', 'btn', 'Show');
      show.addEventListener('click', () => {
        if (list.childElementCount) {
          list.replaceChildren();
          show.textContent = 'Show';
        } else {
          show.textContent = 'Hide';
          loadBookmarks(book, list);
        }
      });
      head.append(info, show);
      block.append(head, list);
      container.appendChild(block);
    }
    if (!seen.size) showEmpty(container, 'No bookmarks yet');
  } catch (error) {
    showEmpty(container, 'Failed to load bookmarks');
  }
}

loadBooks();
