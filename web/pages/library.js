const FIELDS = [
  ['title', 'Title'], ['author', 'Author'], ['series', 'Series'], ['genre', 'Genre'],
  ['borrowedFrom', 'Borrowed from']
];
const MAX_CUSTOM_FIELDS = 6;
let books = [];
let config = {hidden: {}, custom: []};
const picked = new Set();
let descending = false;

const $ = (id) => document.getElementById(id);

function element(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

function button(text, action) {
  const node = element('button', 'btn', text);
  node.type = 'button';
  node.addEventListener('click', action);
  return node;
}

function showEmpty(text) {
  $('books').replaceChildren(element('p', 'empty', text));
}

async function post(url, body) {
  const response = await fetch(url, {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify(body)
  });
  if (!response.ok) throw new Error(await response.text());
}

const fileType = (book) => {
  const extension = book.path.slice(book.path.lastIndexOf('.') + 1).toLowerCase();
  if (extension.startsWith('xt')) return 'XTC';
  return extension === 'md' ? 'Markdown' : extension.toUpperCase();
};
const VALUE_FILTERS = [
  ['author', 'Any author', (book) => book.author],
  ['genre', 'Any genre', (book) => book.genre],
  ['type', 'Any type', fileType]
];

// The lists offer only what the books actually have.
function fillFilters() {
  for (const [id, any, valueOf] of VALUE_FILTERS) {
    const list = $(id);
    const previous = list.value;
    const values = [...new Set(books.map(valueOf).filter(Boolean))].sort((a, b) => a.localeCompare(b));
    list.replaceChildren(new Option(any, ''), ...values.map((value) => new Option(value, value)));
    if (values.includes(previous)) list.value = previous;
  }
}

function visibleBooks() {
  const needle = $('search').value.trim().toLowerCase();
  const loan = $('loan').value;
  const sort = $('sort').value;
  const wanted = VALUE_FILTERS.map(([id, , valueOf]) => [$(id).value, valueOf]).filter(([value]) => value);
  const shown = books.filter((book) => {
    if (needle && !(book.title + ' ' + book.author).toLowerCase().includes(needle)) return false;
    if (loan === 'borrowed' && !(book.dueAt > 0)) return false;
    if (loan === 'expired' && !book.expired) return false;
    return wanted.every(([value, valueOf]) => valueOf(book) === value);
  });
  const byTitle = (a, b) => a.title.localeCompare(b.title);
  shown.sort((a, b) => {
    if (sort === 'title') return byTitle(a, b);
    // Borrowed books first, soonest due at the top.
    if (sort === 'due') return (a.dueAt || Infinity) - (b.dueAt || Infinity) || byTitle(a, b);
    return a[sort].localeCompare(b[sort]) || byTitle(a, b);
  });
  if (!descending) return shown;
  shown.reverse();
  // Books without a due date stay after the borrowed ones.
  if (sort === 'due') shown.sort((a, b) => Number(!a.dueAt) - Number(!b.dueAt));
  return shown;
}

const NEW_GENRE = '\u0000new';

// A plain dropdown of genres; "Add new genre" opens a box to type one in.
function genrePicker(current) {
  const node = element('div', 'genre-pick');
  const list = element('select');
  const typed = element('input');
  typed.placeholder = 'New genre';
  typed.maxLength = 120;
  typed.hidden = true;
  const names = [...new Set([...(config.genres || []), ...books.map((book) => book.genre), current])]
    .filter(Boolean).sort((a, b) => a.localeCompare(b));
  list.replaceChildren(new Option('Choose a genre...', ''), ...names.map((name) => new Option(name, name)),
    new Option('Add new genre...', NEW_GENRE));
  list.value = current;
  list.addEventListener('change', () => {
    typed.hidden = list.value !== NEW_GENRE;
    if (!typed.hidden) typed.focus();
  });
  node.append(list, typed);
  return {node, get value() { return list.value === NEW_GENRE ? typed.value.trim() : list.value; }};
}

function editForm(book, container) {
  const form = element('form', 'edit');
  const inputs = {};
  const addInput = (label, value) => {
    const row = element('label', 'field', label);
    const input = element('input');
    input.value = value;
    row.append(input);
    form.append(row);
    return input;
  };
  for (const [key, label] of FIELDS) {
    if (key !== 'genre') {
      inputs[key] = addInput(label, book[key]);
      continue;
    }
    const row = element('div', 'field', label);
    inputs.genre = genrePicker(book.genre);
    row.append(inputs.genre.node);
    form.append(row);
  }
  const extras = config.custom.map(({name}) => [name, book.custom[name] || '', addInput(name, book.custom[name] || '')]);
  const save = element('button', 'btn', 'Save');
  save.type = 'submit';
  form.append(save, button('Cancel', () => form.remove()));
  form.addEventListener('submit', async (event) => {
    event.preventDefault();
    const changes = {path: book.path};
    for (const [key] of FIELDS) {
      if (inputs[key].value !== book[key]) changes[key] = inputs[key].value;
    }
    for (const [name, before, input] of extras) {
      if (input.value !== before) (changes.custom ||= {})[name] = input.value;
    }
    save.disabled = true;
    try {
      if (Object.keys(changes).length > 1) await post('/api/library/edit', changes);
      await load();
    } catch (error) {
      save.disabled = false;
      alert(error.message);
    }
  });
  container.append(form);
}

async function remove(book) {
  if (!confirm('Remove "' + book.title + '" from the reader?')) return;
  try {
    await post('/api/library/remove', {path: book.path});
    await load();
  } catch (error) {
    alert(error.message);
  }
}

function bookRow(book) {
  const node = element('div', 'book');
  const row = element('div', 'row');
  const info = element('div', 'row-info');
  info.append(element('strong', '', book.title));
  const details = [book.author, book.series, book.genre].filter(Boolean).join(' · ');
  if (details) info.append(element('div', 'family-meta', details));
  const loan = [book.due, book.borrowedFrom].filter(Boolean).join(', ');
  for (const {name} of config.custom) {
    if (book.custom[name]) info.append(element('div', 'family-meta', name + ': ' + book.custom[name]));
  }
  if (loan) info.append(element('div', book.expired ? 'loan expired' : 'loan', loan));
  const actions = element('div', 'actions');
  if (book.expired) {
    actions.append(button('Remove from device', () => remove(book)));
  } else {
    actions.append(button('Edit', () => {
      // A second press closes the panel.
      const open = node.querySelector('form');
      if (open) open.remove();
      else editForm(book, node);
    }), button('Delete', () => remove(book)));
  }
  const pick = element('input', 'pick');
  pick.type = 'checkbox';
  pick.checked = picked.has(book.path);
  pick.setAttribute('aria-label', 'Select ' + book.title);
  pick.addEventListener('change', () => {
    if (pick.checked) picked.add(book.path);
    else picked.delete(book.path);
    updateBulk();
  });
  row.append(pick, info, actions);
  node.append(row);
  return node;
}

function updateBulk() {
  $('bulk').hidden = picked.size === 0;
  $('pickedCount').textContent = picked.size + ' selected';
}

let bulkGenre = null;

// Genre gets the dropdown; every other field takes typing.
function showBulkValue() {
  const genre = $('bulkField').value === 'genre';
  $('bulkValue').hidden = genre;
  $('bulkGenre').hidden = !genre;
  if (genre) {
    bulkGenre = genrePicker('');
    $('bulkGenre').replaceChildren(bulkGenre.node);
  }
}

function fillBulkFields() {
  const previous = $('bulkField').value;
  const options = FIELDS.slice(1).map(([key, label]) => new Option(label, key));
  for (const {name} of config.custom) options.push(new Option(name, 'custom:' + name));
  $('bulkField').replaceChildren(...options);
  if (options.some((option) => option.value === previous)) $('bulkField').value = previous;
  showBulkValue();
}

// One book per request: the reader handles them one at a time anyway.
async function applyBulk() {
  const field = $('bulkField').value;
  const value = field === 'genre' ? bulkGenre.value : $('bulkValue').value.trim();
  const label = $('bulkField').selectedOptions[0].text;
  const question = value
    ? 'Set ' + label + ' to "' + value + '" on ' + picked.size + ' books?'
    : 'Clear your ' + label + ' changes on ' + picked.size + ' books?';
  if (!confirm(question)) return;
  $('bulkApply').disabled = true;
  let done = 0;
  try {
    for (const path of picked) {
      const changes = {path};
      if (field.startsWith('custom:')) changes.custom = {[field.slice(7)]: value};
      else changes[field] = value;
      await post('/api/library/edit', changes);
      $('pickedCount').textContent = 'Saving ' + (++done) + ' of ' + picked.size;
    }
    picked.clear();
    $('bulkValue').value = '';
  } catch (error) {
    alert('Saved ' + done + ' of ' + picked.size + '. ' + error.message);
  }
  $('bulkApply').disabled = false;
  await load();
}

function render() {
  updateBulk();
  const shown = visibleBooks();
  if (!shown.length) {
    showEmpty(books.length ? 'No matching books.' : 'No books listed yet. Open Library on the reader once.');
    return;
  }
  $('books').replaceChildren(...shown.map(bookRow));
}

async function saveFields(change) {
  const next = structuredClone(config);
  change(next);
  try {
    await post('/api/library/fields', next);
  } catch (error) {
    alert(error.message);
  }
  await load();
}

function fieldRow(label, hidden, onToggle, onRemove) {
  const row = element('div', 'row');
  const toggle = element('label', 'row-info');
  const box = element('input');
  box.type = 'checkbox';
  box.checked = hidden;
  box.addEventListener('change', () => onToggle(box.checked));
  toggle.append(box, ' Hide ' + label + ' on the reader');
  row.append(toggle);
  if (onRemove) row.append(button('Remove', onRemove));
  return row;
}

function renderFields() {
  const builtIn = FIELDS.slice(1).map(([key, label]) =>
    fieldRow(label, !!config.hidden[key], (hidden) => saveFields((next) => { next.hidden[key] = hidden; })));
  const custom = config.custom.map((field, index) =>
    fieldRow(field.name, field.hidden,
      (hidden) => saveFields((next) => { next.custom[index].hidden = hidden; }),
      () => saveFields((next) => { next.custom.splice(index, 1); })));
  $('fieldList').replaceChildren(...builtIn, ...custom);
  $('addField').hidden = config.custom.length >= MAX_CUSTOM_FIELDS;
}

async function getJson(url) {
  const response = await fetch(url);
  if (!response.ok) throw new Error(await response.text());
  return response.json();
}

async function load() {
  try {
    config = await getJson('/api/library/fields');
    books = await getJson('/api/library');
    renderFields();
    fillBulkFields();
    for (const path of [...picked]) {
      if (!books.some((book) => book.path === path)) picked.delete(path);
    }
    fillFilters();
    render();
  } catch (error) {
    showEmpty('Could not load the library: ' + error.message);
  }
}

$('addField').addEventListener('submit', (event) => {
  event.preventDefault();
  const name = $('fieldName').value.trim();
  const taken = [...FIELDS.map(([, label]) => label), ...config.custom.map((field) => field.name)];
  if (!name || name.startsWith('@') || taken.some((used) => used.toLowerCase() === name.toLowerCase())) return;
  $('fieldName').value = '';
  saveFields((next) => { next.custom.push({name, hidden: false}); });
});
$('bulkApply').addEventListener('click', applyBulk);
$('selectShown').addEventListener('click', () => {
  for (const book of visibleBooks()) picked.add(book.path);
  render();
});
$('clearPicked').addEventListener('click', () => {
  picked.clear();
  render();
});
$('bulkField').addEventListener('change', showBulkValue);
$('direction').addEventListener('click', () => {
  descending = !descending;
  const name = descending ? 'Descending' : 'Ascending';
  $('direction').textContent = descending ? '\u2193' : '\u2191';
  $('direction').title = name;
  $('direction').setAttribute('aria-label', name);
  render();
});
$('search').addEventListener('input', render);
$('sort').addEventListener('change', render);
for (const id of ['author', 'genre', 'type', 'loan']) $(id).addEventListener('change', render);
load();
