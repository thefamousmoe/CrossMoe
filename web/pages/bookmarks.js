// Matches the reader's limit: 63 bytes of UTF-8 per name.
const MAX_NAME_BYTES = 63;
const CUSTOM_SORT = '0';
const NO_PARAGRAPH = 65535;

const openBooks = new Set();
let moving = null;
let queue = Promise.resolve();

function element(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

function button(text, action) {
  const node = element('button', 'btn', text);
  node.addEventListener('click', action);
  return node;
}

function showEmpty(container, text) {
  container.replaceChildren(element('p', 'empty', text));
}

// Changes run one at a time, so each one is sent with up to date row numbers.
function serial(task) {
  const run = queue.then(task);
  queue = run.catch(() => {});
  return run;
}

async function getJson(url) {
  const response = await fetch(url);
  if (!response.ok) throw new Error(await response.text());
  return response.json();
}

async function post(url, body) {
  const response = await fetch(url, {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify(body)
  });
  if (!response.ok) throw new Error(await response.text());
}

function bookQuery(book) {
  return 'type=' + encodeURIComponent(book.type) + '&path=' + encodeURIComponent(book.path);
}

function rowRequest(state, row, extra) {
  return Object.assign({
    path: state.book.path, type: state.book.type, index: row.data.index,
    spine: row.data.spine, position: row.data.position
  }, extra);
}

function label(data) {
  return data.text || data.chapter || 'Unknown chapter';
}

function busyMoving() {
  if (!moving) return false;
  showWebToast('Press Done or Cancel on the bookmark you are moving first', true);
  return true;
}

// ---- List ----

// Redraws a book in the reader's order. Rows are reused, so a half typed name
// and an open preview survive.
async function sync(state) {
  const list = await getJson('/api/bookmarks/list?' + bookQuery(state.book));
  const bookmarks = list.bookmarks;
  state.sort = String(list.sort);
  state.select.value = state.sort;
  const rows = new Map();
  bookmarks.forEach((data, position) => {
    let row = state.rows.get(data.index);
    if (row && row.data.spine === data.spine && row.data.position === data.position) {
      row.data = data;
      if (!row.editing) showRow(state, row);
    } else {
      row = makeRow(state, data);
    }
    rows.set(data.index, row);
    const current = state.list.children[position];
    if (current !== row.node) state.list.insertBefore(row.node, current || null);
  });
  while (state.list.children.length > bookmarks.length) state.list.lastChild.remove();
  state.rows = rows;
}

async function refresh(state) {
  try {
    await sync(state);
  } catch (error) {
    showWebToast('Saved, but the list could not be reloaded. Reload the page.', true);
  }
}

function makeRow(state, data) {
  const row = {data: data, editing: false, node: element('div', 'bookmark'), main: element('div', 'row'), preview: null};
  row.node.appendChild(row.main);
  showRow(state, row);
  return row;
}

function rowInfo(row) {
  const info = element('div', 'row-info');
  info.appendChild(element('div', '', label(row.data)));
  if (row.data.text && row.data.chapter) info.appendChild(element('span', 'family-meta', row.data.chapter));
  return info;
}

function showRow(state, row) {
  if (moving && moving.row === row) return;
  row.editing = false;
  const actions = element('div', 'actions');
  if (state.book.type === 'epub') actions.appendChild(button('Preview', () => togglePreview(state, row)));
  actions.append(
    button('Rename', () => editRow(state, row)),
    button('Move', () => startMove(state, row)),
    button('Delete', () => deleteRow(state, row)));
  row.main.replaceChildren(rowInfo(row), actions);
}

// ---- Rename ----

function editRow(state, row) {
  if (busyMoving()) return;
  row.editing = true;
  const input = element('input');
  input.type = 'text';
  input.value = row.data.renamed ? row.data.text : '';
  input.placeholder = 'Name this bookmark';
  const submit = () => {
    if (busyMoving() || save.disabled) return;
    const name = input.value.trim();
    if (!name) return showWebToast('Type a name first', true);
    if (new TextEncoder().encode(name).length > MAX_NAME_BYTES) return showWebToast('That name is too long', true);
    save.disabled = true;
    serial(async () => {
      try {
        await post('/api/bookmarks/rename', rowRequest(state, row, {name: name}));
      } catch (error) {
        save.disabled = false;
        showWebToast('Not saved, your text is still here: ' + error.message, true);
        return;
      }
      row.data.text = name;
      row.data.renamed = true;
      showRow(state, row);
      showWebToast('Saved');
      await refresh(state);
    });
  };
  const save = button('Save', submit);
  const cancel = button('Cancel', () => showRow(state, row));
  input.addEventListener('keydown', event => {
    if (event.key === 'Enter') submit();
    if (event.key === 'Escape') cancel.click();
  });
  const actions = element('div', 'actions');
  actions.append(save, cancel);
  row.main.replaceChildren(input, actions);
  input.focus();
}

// ---- Delete ----

async function deleteRow(state, row) {
  if (busyMoving()) return;
  if (!await showWebConfirm('Delete this bookmark?\n' + label(row.data))) return;
  serial(async () => {
    if (!row.node.isConnected) return;
    const index = row.data.index;
    try {
      await post('/api/bookmarks/delete', rowRequest(state, row));
    } catch (error) {
      showWebToast('Could not delete: ' + error.message, true);
      return;
    }
    closePreview(row);
    row.node.remove();
    // The bookmarks stored after this one all moved up a place.
    const rows = new Map();
    for (const other of state.rows.values()) {
      if (other === row) continue;
      if (other.data.index > index) other.data.index--;
      rows.set(other.data.index, other);
    }
    state.rows = rows;
    showWebToast('Deleted');
    state.book.count = rows.size;
    state.count.textContent = countText(rows.size);
    if (rows.size) {
      await refresh(state);
    } else {
      openBooks.delete(state);
      state.block.remove();
      const books = document.getElementById('books');
      if (!books.childElementCount) showEmpty(books, 'No bookmarks yet');
    }
  });
}

// ---- Sort and Move ----

async function saveSort(state, value) {
  await post('/api/bookmarks/sort', {path: state.book.path, type: state.book.type, sort: Number(value)});
  await sync(state);
}

function changeSort(state) {
  const value = state.select.value;
  if (busyMoving()) {
    state.select.value = state.sort;
    return;
  }
  serial(async () => {
    try {
      await saveSort(state, value);
    } catch (error) {
      state.select.value = state.sort;
      showWebToast('Could not sort: ' + error.message, true);
    }
  });
}

// The row being moved stays in sight.
function follow(node) {
  node.scrollIntoView({block: 'nearest'});
}

function startMove(state, row) {
  if (busyMoving()) return;
  serial(async () => {
    if (moving) return;
    try {
      // Only the custom order can be rearranged, as on the reader.
      await sync(state);
      if (state.sort !== CUSTOM_SORT) await saveSort(state, CUSTOM_SORT);
    } catch (error) {
      showWebToast('Could not start moving: ' + error.message, true);
      return;
    }
    if (!row.node.isConnected) return;
    moving = {state: state, row: row, next: row.node.nextSibling};
    row.editing = false;
    row.node.classList.add('moving');
    const actions = element('div', 'actions');
    actions.append(
      button('Up', () => {
        if (row.node.previousSibling) state.list.insertBefore(row.node, row.node.previousSibling);
        follow(row.node);
      }),
      button('Down', () => {
        if (row.node.nextSibling) state.list.insertBefore(row.node.nextSibling, row.node);
        follow(row.node);
      }),
      button('Done', finishMove),
      button('Cancel', cancelMove));
    row.main.replaceChildren(rowInfo(row), actions);
    follow(row.node);
  });
}

function endMove() {
  const {state, row} = moving;
  moving = null;
  row.node.classList.remove('moving');
  showRow(state, row);
}

function cancelMove() {
  if (!moving) return;
  const node = moving.row.node;
  moving.state.list.insertBefore(node, moving.next);
  endMove();
  follow(node);
}

function finishMove() {
  serial(async () => {
    if (!moving) return;
    const {state, row} = moving;
    const to = Array.prototype.indexOf.call(state.list.children, row.node);
    if (to !== row.data.index) {
      try {
        await post('/api/bookmarks/move', rowRequest(state, row, {to: to}));
      } catch (error) {
        showWebToast('Could not move: ' + error.message, true);
        return;
      }
      // In the custom order a row's place on screen is its stored place.
      const nodes = Array.from(state.list.children);
      const rows = new Map();
      for (const other of state.rows.values()) {
        other.data.index = nodes.indexOf(other.node);
        rows.set(other.data.index, other);
      }
      state.rows = rows;
      showWebToast('Moved');
    }
    endMove();
    await refresh(state);
  });
}

// ---- Page preview ----
// The reader only hands over single files from inside the EPUB. The page is
// picked out here, and anything doubtful shows "Preview not available" and why.

// A reason fit to show the reader of the page.
class NoPreview extends Error {}

function entryUrl(state, name) {
  return '/api/bookmarks/entry?path=' + encodeURIComponent(state.book.path) + '&name=' + encodeURIComponent(name);
}

// The reader sends files as they are packed in the book; they are unpacked here.
async function unpack(bytes, name) {
  if (typeof DecompressionStream !== 'function') {
    throw new NoPreview('this web browser is too old to unpack the book');
  }
  try {
    const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('deflate-raw'));
    return await new Response(stream).arrayBuffer();
  } catch (error) {
    throw new NoPreview(name + ' in the book could not be unpacked');
  }
}

// One file from inside the book, as text or bytes. With optional set, a file
// the book does not have gives null.
async function readEntry(state, name, kind, optional) {
  let response;
  let bytes;
  try {
    response = await fetch(entryUrl(state, name));
    if (optional && response.status === 404) return null;
    // Every book has this file, so without it the book itself is the trouble.
    if (response.status === 404 && name === 'META-INF/container.xml') {
      throw new NoPreview('the book is no longer on the card, or could not be opened');
    }
    if (!response.ok) {
      throw new NoPreview('the reader could not open ' + name + ' in the book (error ' + response.status + ')');
    }
    bytes = await response.arrayBuffer();
  } catch (error) {
    if (error instanceof NoPreview) throw error;
    // Which of the two tells a reader that went away from one that gave up.
    throw new NoPreview(response ? 'the reader stopped part way through ' + name
                                 : 'the reader did not answer when asked for ' + name);
  }
  if (response.headers.get('X-Zip-Method') === 'deflate') bytes = await unpack(bytes, name);
  return kind === 'arrayBuffer' ? bytes : new TextDecoder().decode(bytes);
}

function parseXml(source, type) {
  const doc = new DOMParser().parseFromString(source, type);
  return doc.getElementsByTagName('parsererror').length ? null : doc;
}

function xmlElements(doc, name) {
  return Array.from(doc.getElementsByTagNameNS('*', name));
}

function resolvePath(base, href) {
  let clean = href.split('#')[0];
  try {
    clean = decodeURIComponent(clean);
  } catch (error) {
    // A lone % is part of the name.
  }
  const parts = base.split('/').slice(0, -1);
  for (const part of clean.split('/')) {
    if (part === '..') parts.pop();
    else if (part && part !== '.') parts.push(part);
  }
  return parts.join('/');
}

async function loadPackage(state) {
  const unreadable = () => new NoPreview("the book's list of chapters could not be read");
  const container = parseXml(await readEntry(state, 'META-INF/container.xml'), 'application/xml');
  const rootfile = container && xmlElements(container, 'rootfile')[0];
  if (!rootfile) throw unreadable();
  const opfPath = rootfile.getAttribute('full-path');
  const opf = parseXml(await readEntry(state, opfPath), 'application/xml');
  if (!opf) throw unreadable();
  const hrefs = new Map();
  for (const item of xmlElements(opf, 'item')) {
    hrefs.set(item.getAttribute('id'), resolvePath(opfPath, item.getAttribute('href') || ''));
  }
  // Numbered as the reader numbers them: references with no file are skipped.
  const spine = xmlElements(opf, 'itemref').map(ref => hrefs.get(ref.getAttribute('idref'))).filter(Boolean);
  const locked = new Set();
  const source = await readEntry(state, 'META-INF/encryption.xml', 'text', true);
  if (source !== null) {
    const encryption = parseXml(source, 'application/xml');
    if (!encryption) throw new NoPreview('the book may be copy protected (DRM)');
    for (const ref of xmlElements(encryption, 'CipherReference')) {
      locked.add(resolvePath('', ref.getAttribute('URI') || ''));
    }
  }
  return {spine: spine, locked: locked};
}

const BLOCK_TAGS = new Set(['p', 'div', 'h1', 'h2', 'h3', 'h4', 'h5', 'h6', 'li', 'br', 'tr', 'blockquote', 'section']);

function readChapter(source, path) {
  const doc = parseXml(source, 'application/xhtml+xml') || new DOMParser().parseFromString(source, 'text/html');
  const chapter = {text: '', paragraphs: [], images: []};
  const newLine = () => {
    if (chapter.text && !chapter.text.endsWith('\n')) chapter.text += '\n';
  };
  const walk = node => {
    if (node.nodeType === 3) {
      // The reader saves accented letters composed, so compare them that way.
      chapter.text += node.nodeValue.normalize('NFC').replace(/\s+/g, ' ');
      return;
    }
    if (node.nodeType !== 1) return;
    const tag = node.localName.toLowerCase();
    if (tag === 'script' || tag === 'style' || node.hasAttribute('hidden')) return;
    if (/display\s*:\s*none/i.test(node.getAttribute('style') || '')) return;
    if (node.getAttribute('epub:type') === 'pagebreak' || node.getAttribute('role') === 'doc-pagebreak') return;
    if (tag === 'img' || tag === 'image') {
      const href = node.getAttribute(tag === 'img' ? 'src' : 'xlink:href') || node.getAttribute('href');
      if (href) chapter.images.push(resolvePath(path, href));
      return;
    }
    if (BLOCK_TAGS.has(tag)) newLine();
    if (tag === 'p') chapter.paragraphs.push(chapter.text.length);
    for (const child of node.childNodes) walk(child);
    if (BLOCK_TAGS.has(tag)) newLine();
  };
  walk(doc.getElementsByTagName('body')[0]);
  return chapter;
}

// Drops spaces and hyphens, which page layout adds and removes.
function squash(text) {
  let chars = '';
  const places = [];
  for (let i = 0; i < text.length; i++) {
    if (/[\s\-\u00ad\u2010\u200b]/.test(text[i])) continue;
    for (const c of text[i].toLowerCase()) {
      chars += c;
      places.push(i);
    }
  }
  return {chars: chars, places: places};
}

// The page's saved words without what the reader adds to a page and the book
// does not have: table cell labels, the text shown for a missing picture, and
// list numbers and bullets. The saved words may stop part way through a label.
function bookWords(snippet) {
  return snippet
    .replace(/Tab Row \d+, Cell \d+:/g, ' ')
    .replace(/Tab(?: Row(?: \d+,?(?: Cell(?: \d+:?)?)?)?)?$/, ' ')
    .replace(/\[Image:[^\]]*(?:\]|$)/g, ' ')
    .replace(/(^|\s)(?:\d+\.|\u2022)(?=\s|$)/g, ' ');
}

// Where the page's first words are in the chapter. Throws if that is not certain.
function findSnippet(text, snippet, progress) {
  const all = squash(text);
  // As saved first: a number or label may really be in the book.
  let wanted = squash(snippet.normalize('NFC')).chars;
  if (all.chars.indexOf(wanted) < 0) wanted = squash(bookWords(snippet.normalize('NFC'))).chars;
  const missing = "the page's first words were not found in the chapter";
  if (!wanted) throw new NoPreview(missing);
  const found = [];
  for (let at = all.chars.indexOf(wanted); at >= 0; at = all.chars.indexOf(wanted, at + 1)) {
    const place = all.places[at];
    found.push({place: place, miss: Math.abs(place / text.length - progress)});
  }
  if (!found.length) throw new NoPreview(missing);
  found.sort((a, b) => a.miss - b.miss);
  if (found.length === 1) {
    if (wanted.length >= 20 || found[0].miss <= 0.25) return found[0].place;
    throw new NoPreview("too few of the page's words are saved to be sure of the spot");
  }
  if (found[0].miss <= 0.1 && found[1].miss >= found[0].miss + 0.15) return found[0].place;
  throw new NoPreview("the page's first words come up more than once in the chapter");
}

function excerpt(text, start, length) {
  let end = Math.min(text.length, start + length);
  while (end < text.length && !/\s/.test(text[end])) end++;
  return text.slice(start, end).trim() + (end < text.length ? '...' : '');
}

// The paragraph the page starts in, for renamed bookmarks, whose page words
// were replaced by the name.
function paragraphPassage(chapter, data, progress) {
  const count = chapter.paragraphs.length;
  if (data.paragraph === NO_PARAGRAPH || !count || data.paragraph > count) return null;
  const start = data.paragraph ? chapter.paragraphs[data.paragraph - 1] : 0;
  const end = data.paragraph < count ? chapter.paragraphs[data.paragraph] : chapter.text.length;
  // A count that disagrees with how far into the chapter the page is, is wrong.
  if (progress < start / chapter.text.length - 0.15 || progress > end / chapter.text.length + 0.15) return null;
  return excerpt(chapter.text, start, Math.max(900, end - start + 300));
}

async function loadImage(state, name) {
  const types = {jpg: 'image/jpeg', jpeg: 'image/jpeg', png: 'image/png', gif: 'image/gif'};
  const type = types[name.split('.').pop().toLowerCase()];
  if (!type) throw new NoPreview('the picture is a kind this page cannot show');
  const bytes = await readEntry(state, name, 'arrayBuffer');
  const image = new Image();
  image.src = URL.createObjectURL(new Blob([bytes], {type: type}));
  try {
    await image.decode();
  } catch (error) {
    URL.revokeObjectURL(image.src);
    throw new NoPreview('the picture could not be opened');
  }
  return image;
}

// Picks the picture for this page. With several in a chapter, that needs one
// picture per page, so each must be too tall to share a 528x792 reader page.
async function pagePicture(state, pack, chapter, progress) {
  const count = chapter.images.length;
  const place = progress * count;
  const index = count === 1 ? 0 : Math.round(place);
  const unsure = () => new NoPreview("it can't tell which picture is on this page");
  if (!count || index >= count || (count > 1 && Math.abs(place - index) > 0.01)) throw unsure();
  let wanted = null;
  for (let i = 0; i < count; i++) {
    if (count === 1 && pack.locked.has(chapter.images[i])) throw new NoPreview('the picture is copy protected (DRM)');
    const image = await loadImage(state, chapter.images[i]);
    const tall = image.naturalHeight * Math.min(1, 528 / image.naturalWidth) > 400;
    if (i === index && !pack.locked.has(chapter.images[i])) wanted = image;
    else URL.revokeObjectURL(image.src);
    if (count > 1 && !tall) {
      if (wanted) URL.revokeObjectURL(wanted.src);
      throw unsure();
    }
  }
  if (!wanted) throw new NoPreview('the picture is copy protected (DRM)');
  return wanted;
}

async function findPage(state, data) {
  state.pack = state.pack || await loadPackage(state);
  const path = state.pack.spine[data.spine];
  if (!path) throw new NoPreview('the chapter is no longer in the book');
  if (state.pack.locked.has(path)) throw new NoPreview('the book is copy protected (DRM)');
  const chapter = readChapter(await readEntry(state, path), path);
  const progress = data.position / 1000000;
  const letters = squash(chapter.text).chars.length;
  const pictureChapter = chapter.images.length > 0 && letters <= 200;

  if (data.renamed) {
    if (!chapter.images.length) {
      const passage = paragraphPassage(chapter, data, progress);
      if (!passage) {
        throw new NoPreview("this bookmark was renamed, and its spot can't be worked out from the book's paragraphs");
      }
      return {caption: 'The bookmarked page starts somewhere in this passage:', text: passage};
    }
    // Under a chapter title, the first page may hold the title alone, and a
    // renamed bookmark no longer says which. Later pages are pictures.
    const sure = letters === 0 || (pictureChapter && progress > 0);
    if (!sure) throw new NoPreview("this bookmark was renamed, and it can't tell which page of the chapter it was");
    return {caption: 'The bookmarked page:', picture: await pagePicture(state, state.pack, chapter, progress)};
  }

  if (!data.text || !bookWords(data.text).trim()) {
    // A page with no words of its own is a picture page.
    if (chapter.images.length !== 1 && !pictureChapter) throw new NoPreview('no words were saved for this page');
    return {caption: 'The bookmarked page:', picture: await pagePicture(state, state.pack, chapter, progress)};
  }

  const start = findSnippet(chapter.text, data.text, progress);
  const picture = pictureChapter ? await pagePicture(state, state.pack, chapter, progress) : null;
  return {
    caption: 'From the first words of the bookmarked page:',
    text: excerpt(chapter.text, start, pictureChapter ? 200 : 900),
    picture: picture
  };
}

function closePreview(row) {
  if (!row.preview) return;
  const image = row.preview.querySelector('img');
  if (image) URL.revokeObjectURL(image.src);
  row.preview.remove();
  row.preview = null;
}

async function togglePreview(state, row) {
  if (row.preview) return closePreview(row);
  const box = element('div', 'preview');
  box.appendChild(element('span', 'family-meta', 'Loading preview...'));
  row.preview = box;
  row.node.appendChild(box);
  let page = null;
  let reason = 'something went wrong on this web page';
  try {
    page = await findPage(state, row.data);
  } catch (error) {
    console.warn('Preview:', error);
    if (error instanceof NoPreview) reason = error.message;
  }
  if (row.preview !== box) {
    // Closed while loading.
    if (page && page.picture) URL.revokeObjectURL(page.picture.src);
    return;
  }
  if (!page) {
    box.replaceChildren(element('span', 'family-meta', 'Preview not available: ' + reason + '.'));
    return;
  }
  box.replaceChildren(element('span', 'family-meta', page.caption));
  if (page.picture) {
    page.picture.alt = 'Picture on the bookmarked page';
    box.appendChild(page.picture);
  }
  if (page.text) box.appendChild(element('p', '', page.text));
}

// ---- Books ----

function countText(count) {
  return count + (count === 1 ? ' bookmark' : ' bookmarks');
}

function addBook(container, book) {
  const block = element('div', 'book');
  const head = element('div', 'row');
  const info = element('div', 'row-info');
  info.appendChild(element('div', '', book.title || book.path));
  const count = element('span', 'family-meta', countText(book.count));
  info.appendChild(count);
  const list = element('div');
  const select = element('select');
  for (const [value, text] of [['1', 'Book order'], ['0', 'Custom'], ['2', 'A to Z'], ['3', 'Z to A']]) {
    const option = element('option', '', text);
    option.value = value;
    select.appendChild(option);
  }
  const sortLabel = element('label', 'sort', 'Sort');
  sortLabel.appendChild(select);
  const state = {book: book, block: block, list: list, count: count, select: select, sort: CUSTOM_SORT,
    rows: new Map(), pack: null};
  select.addEventListener('change', () => changeSort(state));
  list.hidden = true;
  sortLabel.hidden = true;
  const show = button('Show', () => {
    // Hiding keeps the rows, so nothing typed is lost.
    if (!list.hidden) {
      if (moving && moving.state === state) cancelMove();
      list.hidden = true;
      sortLabel.hidden = true;
      show.textContent = 'Show';
      return;
    }
    list.hidden = false;
    sortLabel.hidden = false;
    show.textContent = 'Hide';
    serial(async () => {
      if (!list.childElementCount) showEmpty(list, 'Loading...');
      try {
        if (!openBooks.has(state)) list.replaceChildren();
        await sync(state);
        openBooks.add(state);
      } catch (error) {
        openBooks.delete(state);
        state.rows = new Map();
        showEmpty(list, 'Could not load: ' + error.message);
      }
    });
  });
  head.append(info, show);
  block.append(head, sortLabel, list);
  container.appendChild(block);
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
      addBook(container, book);
    }
    if (!seen.size) showEmpty(container, 'No bookmarks yet');
  } catch (error) {
    showEmpty(container, 'Failed to load bookmarks');
  }
}

loadBooks();
