// Makes and changes what is on the page.
export function tools(doc: Document) {
  const at = <T extends HTMLElement = HTMLElement>(id: string) => doc.getElementById(id) as T;
  const make = <K extends keyof HTMLElementTagNameMap>(tag: K, props: object = {}, ...inside: (Node | string)[]) => {
    const made = Object.assign(doc.createElement(tag), props);
    made.append(...inside);
    return made;
  };
  const button = (text: string, className: string, click: () => void) => {
    const made = make('button', { type: 'button', className }, text);
    made.addEventListener('click', click);
    return made;
  };
  const say = (element: Element, text: string) => {
    if (element.textContent !== text) element.textContent = text;
  };

  // Shows `items` as the children of `list`, keeping those there were, so that a click or the focus isn't lost.
  function fill<T>(list: HTMLElement, items: T[], keyOf: (item: T) => string, create: (key: string) => HTMLElement, update: (row: HTMLElement, item: T) => void) {
    const old = new Map([...list.children].map((row) => [(row as HTMLElement).dataset.key!, row as HTMLElement]));
    const wanted = new Set(items.map(keyOf));
    for (const [key, row] of old) if (!wanted.has(key)) row.remove();
    // The order rests while the mouse or the keyboard is there, or the row about to be clicked could move.
    const inUse = list.matches(':hover, :focus-within');
    items.forEach((item, i) => {
      const key = keyOf(item);
      let row = old.get(key);
      if (!row) {
        row = create(key);
        row.dataset.key = key;
        list.append(row);
      }
      if (!inUse && list.children[i] !== row) list.insertBefore(row, list.children[i] ?? null);
      update(row, item);
    });
  }
  return { at, make, button, say, fill };
}
