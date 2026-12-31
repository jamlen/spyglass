// On a phone, one part of the page at a time (ADR 0024 rule 8).
import { tools } from './dom';

/** Whether something is so now, as `matchMedia` gives it. */
export type Matches = Pick<MediaQueryList, 'matches' | 'addEventListener'>;

const kTabs = [
  { tab: 'map', name: 'Map', icon: '<circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="4"/><path d="M12 12 18.4 5.6"/>' },
  { tab: 'planes', name: 'Aircraft', icon: '<path d="M12 3c1 0 1.5 1.5 1.5 3v3.500l7.5 5v2l-7.5-2.500v4l2.5 1.500v1.500l-4-1-4 1v-1.500l2.5-1.500v-4l-7.5 2.500v-2l7.5-5v-3.500c0-1.5.5-3 1.5-3z"/>' },
  { tab: 'views', name: 'Views', icon: '<path d="M12 21s-6.5-6.2-6.5-11.500a6.5 6.5 0 0 1 13 0c0 5.3-6.5 11.5-6.5 11.500z"/><circle cx="12" cy="9.5" r="2.3"/>' },
  { tab: 'settings', name: 'Settings', icon: '<path d="M4 7h9M18 7h2M4 17h2M11 17h9"/><circle cx="15.5" cy="7" r="2.3"/><circle cx="8.5" cy="17" r="2.3"/>' },
];

export function openTabs(doc: Document, narrow: Matches) {
  const { at, button } = tools(doc);
  const bar = at('tabs');
  const body = doc.body;
  const pick = (chosen: string) => {
    body.dataset.tab = chosen;
    kTabs.forEach(({ tab }, i) => {
      if (tab === chosen) bar.children[i]!.setAttribute('aria-current', 'page');
      else bar.children[i]!.removeAttribute('aria-current');
    });
  };
  for (const { tab, name, icon } of kTabs) {
    const made = button('', 'tab', () => pick(tab));
    made.innerHTML = `<svg aria-hidden="true" viewBox="0 0 24 24" width="24" height="24">${icon}</svg><span>${name}</span>`;
    bar.append(made);
  }
  pick('map');
  const show = () => {
    body.classList.toggle('phone', narrow.matches);
    bar.hidden = !narrow.matches;
  };
  narrow.addEventListener('change', show);
  show();

  const edit = at('edit');
  edit.addEventListener('click', () => {
    edit.textContent = body.classList.toggle('editing') ? 'Done' : 'Edit';
  });
}
