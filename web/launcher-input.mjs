// Translate eagler-touhou/1 fighting controls into SDL keyboard events.
// A source may only release its own keys. A cancel keeps the last serials:
// the launcher resends its current counters immediately after cancellation.
export function launcherInput(sendKey, clock = globalThis) {
  const keyboard = new Set(), buttons = new Set(), stick = new Set(), drag = new Set();
  const pulses = new Map(), held = new Set();
  const serials = {bombSerial: 0, escapeSerial: 0};
  let primary = null, secondary = null, sensitivity = 150;

  function publish() {
    const next = new Set([...keyboard, ...buttons, ...pulses.keys(), ...(primary ? drag : stick)]);
    if (secondary !== null) next.add('KeyC');
    for (const code of held) if (!next.has(code)) { held.delete(code); sendKey(code, false); }
    for (const code of next) if (!held.has(code)) { held.add(code); sendKey(code, true); }
  }
  function press(code) {
    if (pulses.has(code)) clock.clearTimeout(pulses.get(code));
    pulses.set(code, clock.setTimeout(() => { pulses.delete(code); publish(); }, 75));
  }
  function serial(field, code, value) {
    if (!Number.isSafeInteger(value) || value < 0) return;
    if (value > serials[field]) press(code);
    serials[field] = value;
  }
  function direction(keys, x, y) {
    keys.clear();
    // th075's circular 20% dead zone, then eight equal sectors.
    if (!Number.isFinite(x) || !Number.isFinite(y) || Math.hypot(x,y) < 32767 * 0.2) return;
    const limit = Math.max(Math.abs(x),Math.abs(y)) * Math.tan(Math.PI / 8);
    if (Math.abs(x) >= limit) keys.add(x < 0 ? 'ArrowLeft' : 'ArrowRight');
    if (Math.abs(y) >= limit) keys.add(y < 0 ? 'ArrowUp' : 'ArrowDown');
  }
  function updateDrag() {
    if (!primary) return;
    const axis = delta => Math.max(-1, Math.min(1, delta * sensitivity / 8)) * 32767;
    direction(drag, axis(primary.dx), axis(primary.dy));
    if (drag.size) primary.moved = true;
  }
  function controls(message) {
    const m = message.controls ?? message;
    const touchSensitivity = m.touchSensitivity;
    if (touchSensitivity != null) {
      // TOUCH-14: 100–300% scales only the drag distance; the stick and the game's own speeds
      // stay as they are. Any other value is the launcher's error, not a setting to guess at.
      if (!(Number.isFinite(touchSensitivity)&&touchSensitivity>=100&&touchSensitivity<=300)) throw Error('Invalid touch sensitivity');
      sensitivity = Math.max(100,Math.min(300,touchSensitivity));
      updateDrag();
    }
    direction(stick, m.joystickX, m.joystickY);
    buttons.clear();
    // A zero mask releases everything, even if the launcher's saved fire toggle is on.
    if (Number.isInteger(m.actionButtons)) {
      const bits = m.actionButtons & 15;
      if (bits & 8) buttons.add('ArrowUp'); // D is the th175 jump shortcut, Up + Z.
      if (bits & (1|8)) buttons.add('KeyZ');
      if (bits & 2) buttons.add('KeyX');
      if (bits & 4) buttons.add('KeyC');
      if (Number.isSafeInteger(m.bombSerial) && m.bombSerial >= 0) serials.bombSerial = m.bombSerial;
    } else {
      if (m.fireEnabled === true) buttons.add('KeyX');
      if (m.focusEnabled === true) buttons.add('KeyZ');
      serial('bombSerial', 'KeyC', m.bombSerial);
    }
    serial('escapeSerial', 'Escape', m.escapeSerial);
    publish();
  }
  function direct({type, id, x, y}) {
    if (type === 'cancel') return cancelTouch();
    if (!Number.isSafeInteger(id)) return;
    if (type === 'up') {
      if (primary?.id === id) {
        if (Number.isFinite(x) && Number.isFinite(y)) {
          primary.dx = x-primary.x;
          primary.dy = y-primary.y;
          updateDrag();
        }
        if (!primary.moved && secondary === null) press('KeyZ');
        primary = null;
        drag.clear();
      } else if (secondary === id) {
        secondary = null;
      }
    } else if (Number.isFinite(x) && Number.isFinite(y)) {
      if (type === 'down' && primary?.id !== id && secondary !== id) {
        if (!primary) primary = {id, x, y, dx:0, dy:0, moved: secondary !== null};
        else if (secondary === null) {
          primary.moved = true;
          secondary = id;
        }
      } else if (type === 'move' && primary?.id === id) {
        primary.dx = x-primary.x;
        primary.dy = y-primary.y;
        updateDrag();
      }
    }
    publish();
  }
  function cancelTouch() {
    primary = secondary = null;
    for (const timer of pulses.values()) clock.clearTimeout(timer);
    pulses.clear(); buttons.clear(); stick.clear(); drag.clear();
    publish();
  }
  return {
    controls, direct, cancelTouch,
    keyboard(code, down) {
      if (typeof code !== 'string' || !/^(?:Key[A-Z]|Digit[0-9]|F[0-9]{1,2}|Numpad[0-9A-Za-z]+|[A-Za-z]+)$/.test(code)) return;
      if (down) keyboard.add(code); else keyboard.delete(code);
      publish();
    },
    clearKeyboard() { keyboard.clear(); publish(); },
    clear() { keyboard.clear(); cancelTouch(); },
  };
}
