// Light, dark, or as the computer is set (ADR 0021 rule 11).
import type { UITheme } from '../../protocol/generated/ui/messages';
import { tools } from './dom';

export interface ThemeHost {
  /** Asks Spyglass for these colours. */
  setTheme(theme: UITheme): void;
  /** Whether the computer is set to dark, as `matchMedia` gives it. */
  systemDark: Pick<MediaQueryList, 'matches' | 'addEventListener'>;
  /** Has the window's own frame match the page. */
  colourFrame(theme: UITheme, dark: boolean): void;
}

const kSun = '<circle cx="12" cy="12" r="4.5"/><path d="M12 2v2.5M12 19.5V22M2 12h2.5M19.5 12H22M4.9 4.9l1.8 1.8M17.3 17.3l1.8 1.8M4.9 19.1l1.8-1.8M17.3 6.7l1.8-1.8"/>';
const kMoon = '<path d="M20 14.5A8.5 8.5 0 0 1 9.5 4a8.5 8.5 0 1 0 10.5 10.5z"/>';
const kScreen = '<rect x="3" y="4" width="18" height="12.5" rx="1.5"/><path d="M8.5 20.5h7M12 16.5v4"/>';
const kThemes: { theme: UITheme; name: string; icon: string }[] = [
  { theme: 'light', name: 'Light', icon: kSun },
  { theme: 'dark', name: 'Dark', icon: kMoon },
  { theme: 'system', name: 'System', icon: kScreen },
];
const drawn = (icon: string) => `<svg aria-hidden="true" viewBox="0 0 24 24" width="18" height="18">${icon}</svg>`;

/** Fills the menu in, and gives what shows the colours Spyglass says. */
export function openTheme(doc: Document, host: ThemeHost, openMenu: (menu: HTMLElement, open: HTMLElement) => void, closeMenus: () => void) {
  const { at, button } = tools(doc);
  const menu = at('theme');
  const open = menu.querySelector<HTMLElement>('.open')!;
  open.addEventListener('click', () => openMenu(menu, open));
  const picks = kThemes.map(({ theme, name, icon }) => {
    const pick = button('', 'choice', () => {
      host.setTheme(theme);
      closeMenus();
      open.focus();
    });
    pick.innerHTML = `${drawn(icon)}<span>${name}</span>`;
    menu.querySelector('.choices')!.append(pick);
    return pick;
  });

  let chosen: UITheme | undefined; // until Spyglass has said
  let shown = '';
  function show(theme: UITheme = 'system') {
    const dark = theme === 'system' ? host.systemDark.matches : theme === 'dark';
    if (shown === `${theme} ${dark}`) return;
    shown = `${theme} ${dark}`;
    doc.documentElement.classList.toggle('dark', dark);
    host.colourFrame(theme, dark);
    kThemes.forEach((it, i) => {
      picks[i]!.setAttribute('aria-pressed', String(it.theme === theme));
      if (it.theme !== theme) return;
      open.innerHTML = drawn(it.icon);
      open.title = open.ariaLabel = `Colours: ${it.name.toLowerCase()}`;
    });
  }
  host.systemDark.addEventListener('change', () => show(chosen));
  show();
  return (theme: UITheme) => show((chosen = theme));
}
