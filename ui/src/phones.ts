// Phone in the window: how a phone or tablet opens this page too (ADR 0024).
import type { UIPhone } from '../../protocol/generated/ui/messages';
import { tools } from './dom';
import { qrPicture } from './qr';

/** Fills the menu in, and gives what shows how phones can connect; null on one of them, which has no menu. */
export function openPhones(doc: Document, ask: (command: string) => void, openMenu: (menu: HTMLElement, open: HTMLElement) => void) {
  const { at, make, button, say } = tools(doc);
  const menu = at('phones');
  const open = menu.querySelector<HTMLElement>('.open')!;
  open.addEventListener('click', () => openMenu(menu, open));

  const how = make('p');
  const picture = make('div', { className: 'qr' });
  const address = make('b');
  const code = make('b');
  const typed = make('p', {}, 'Or open ', address, ' there and type ', code);
  const about = make('p', { className: 'about' });
  const on = button('Turn on', 'solid', () => ask('phone on'));
  const pair = button('Connect another', 'word', () => ask('phone'));
  const forget = button('Forget all devices', 'word', () => ask('phone forget'));
  const off = button('Turn off', 'word', () => ask('phone off'));
  menu.querySelector('.panel')!.append(how, picture, typed, about, make('div', { className: 'buttons' }, on, pair, forget, off));

  let drawn = '';
  return (phone: UIPhone | null) => {
    menu.hidden = !phone;
    if (!phone) return;
    const pairing = phone.on && !phone.failure && phone.address && phone.code;
    typed.hidden = picture.hidden = !pairing;
    if (pairing) {
      const link = `${phone.address}/#${phone.code}`;
      if (drawn !== link) picture.innerHTML = qrPicture((drawn = link));
      say(address, phone.address!.replace('http://', ''));
      say(code, `${phone.code!.slice(0, 3)} ${phone.code!.slice(3)}`);
    }
    const connected = phone.connected === 1 ? '1 device is connected.' : phone.connected ? `${phone.connected} devices are connected.` : '';
    say(how, !phone.on ? 'See and control Spyglass from a phone or tablet on your home network.'
      : phone.failure ? `No phone can connect: ${phone.failure}.`
        : !phone.address ? 'This PC is on no home network. Connect it to yours first.'
          : pairing ? 'Point your phone’s or tablet’s camera at this.' : connected || 'No device is connected.');
    say(about, !phone.on ? 'Only turn it on in a network you trust: what is sent isn’t encrypted.'
      : pairing ? `${connected} The code is for one device, and works for ten minutes. If the page doesn’t open, check that both are on the same network, and that Windows Firewall allows Spyglass on private networks.`.trim() : '');
    about.hidden = !about.textContent;
    on.hidden = phone.on;
    off.hidden = !phone.on;
    pair.hidden = !phone.on || !!pairing || !phone.address || !!phone.failure;
    say(pair, phone.paired ? 'Connect another' : 'Connect a device');
    forget.hidden = !phone.on || !phone.paired;
  };
}
