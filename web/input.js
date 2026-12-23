// What the player does, gathered as the words that `app/input.blood` describes.

const EVENT = { FRAME: 1, KEY: 2, BUTTON: 3, MOVE: 4, WHEEL: 5, TOUCH: 6, PAD: 7, PAD_GONE: 8, TEXT: 9, FOCUS: 10, CAPTURE: 11, PASTE: 15,
    COMPOSING: 16, TIMES: 17, PRINTED: 18, PAD_KIND: 19, FULLSCREEN: 21 };

// The USB HID usages of the keys, by the names browsers give their places.
const KEYS = new Map([["NumpadDecimal", 99], ["IntlBackslash", 100], ["ContextMenu", 101], ["Power", 102], ["NumpadEqual", 103], ["AudioVolumeMute", 127],
    ["AudioVolumeUp", 128], ["AudioVolumeDown", 129], ["NumpadComma", 133], ["IntlRo", 135], ["KanaMode", 136], ["IntlYen", 137], ["Convert", 138],
    ["NonConvert", 139], ["Lang1", 144], ["Lang2", 145]]);
[..."ABCDEFGHIJKLMNOPQRSTUVWXYZ"].forEach((c, i) => KEYS.set(`Key${c}`, 4 + i));
[..."1234567890"].forEach((c, i) => { KEYS.set(`Digit${c}`, 30 + i); KEYS.set(`Numpad${c}`, 89 + i); });
["Enter", "Escape", "Backspace", "Tab", "Space", "Minus", "Equal", "BracketLeft", "BracketRight", "Backslash", "IntlHash",
    "Semicolon", "Quote", "Backquote", "Comma", "Period", "Slash", "CapsLock"].forEach((c, i) => KEYS.set(c, 40 + i));
for (let i = 1; i <= 12; i++) KEYS.set(`F${i}`, 57 + i);
["PrintScreen", "ScrollLock", "Pause", "Insert", "Home", "PageUp", "Delete", "End", "PageDown", "ArrowRight", "ArrowLeft",
    "ArrowDown", "ArrowUp", "NumLock", "NumpadDivide", "NumpadMultiply", "NumpadSubtract", "NumpadAdd", "NumpadEnter"]
    .forEach((c, i) => KEYS.set(c, 70 + i));
["ControlLeft", "ShiftLeft", "AltLeft", "MetaLeft", "ControlRight", "ShiftRight", "AltRight", "MetaRight"]
    .forEach((c, i) => KEYS.set(c, 224 + i));
const ENTER = 40, BACKSPACE = 42, META = [227, 231];

// Stands in the hidden field, so that deleting shows on keyboards that tell of no keys.
const FILLER = "  ";

const word = new Uint32Array(1), float = new Float32Array(word.buffer);
export const real = bits => { word[0] = bits; return float[0]; };
const bits = x => { float[0] = x; return word[0]; };

// Where a gamepad that the browser knows no layout for has its parts, as Linux tells them: the
// buttons in the order of `PadButton`, with -1 for those it has as axes.
const RAW = {
    xbox: { buttons: 11, places: [0, 1, 2, 3, 4, 5, -1, -1, 6, 7, 9, 10, -1, -1, -1, -1, 8] },
    sony: { buttons: 13, places: [0, 1, 3, 2, 4, 5, 6, 7, 8, 9, 11, 12, -1, -1, -1, -1, 10] },
};

function kind_of(id) {
    if (/xbox|xinput|045e/i.test(id)) return 0;
    if (/054c|dualsense|dualshock|playstation|sony/i.test(id)) return 1;
    return /057e|nintendo|joy-con|switch/i.test(id) ? 2 : 3;
}

// Tells of the gamepads what has changed since it last looked.
class Pads {
    constructor(events) {
        this.events = events;
        this.known = new Map();
    }

    look() {
        const here = new Set();
        for (const pad of navigator.getGamepads?.() ?? []) {
            if (!pad?.connected) continue;
            here.add(pad.index);
            let it = this.known.get(pad.index);
            if (it?.id !== pad.id) {
                if (it?.told) this.events.put(EVENT.PAD_GONE, pad.index);
                this.known.set(pad.index, it = this.meet(pad));
            }
            if (!it.layout) continue;
            const now = it.layout(pad), told = now.join();
            if (told === it.told) continue;
            it.told = told;
            this.events.put(EVENT.PAD, pad.index, ...now);
        }
        for (const [index, it] of this.known) {
            if (here.has(index)) continue;
            this.known.delete(index);
            if (it.told) this.events.put(EVENT.PAD_GONE, index);
        }
    }

    meet(pad) {
        const kind = kind_of(pad.id), it = { id: pad.id, told: "", layout: null };
        const raw = Object.values(RAW)[kind];
        if (pad.mapping === "standard") it.layout = standard;
        else if (raw && pad.buttons.length === raw.buttons && pad.axes.length === 8) it.layout = as_linux(raw.places);
        else console.warn(`The gamepad ${pad.id} is left out: the browser does not know where its buttons are.`);
        if (it.layout) this.events.put(EVENT.PAD_KIND, pad.index, kind);
        return it;
    }
}

const reals = (...all) => all.map(bits);

function standard(pad) {
    let held = 0;
    pad.buttons.forEach((b, i) => { if (b.pressed && i < 17) held |= 1 << i; });
    const [x = 0, y = 0, rx = 0, ry = 0] = pad.axes;
    return [held, ...reals(x, -y, rx, -ry, pad.buttons[6]?.value ?? 0, pad.buttons[7]?.value ?? 0)];
}

function as_linux(places) {
    // Triggers rest at -1, but read 0 until they first move.
    const moved = [false, false];
    return pad => {
        const [x, y, l, rx, ry, r, across, down] = pad.axes;
        const [left, right] = [l, r].map((v, i) => (moved[i] ||= v !== 0) ? (v + 1) / 2 : 0);
        const axes = { 6: left > 0.5, 7: right > 0.5, 12: down < -0.5, 13: down > 0.5, 14: across < -0.5, 15: across > 0.5 };
        let held = 0;
        places.forEach((from, i) => { if (from < 0 ? axes[i] : pad.buttons[from].pressed) held |= 1 << i; });
        return [held, ...reals(x, -y, rx, -ry, left, right)];
    };
}

export class Events {
    // `most` is the longest side that a picture can have. An input that is not `live` hears nothing
    // of the player.
    constructor(canvas, live, most) {
        Object.assign(this, { canvas, live, most, parts: [], fixed: null, box: null, replaying: false, off: new AbortController() });
        Object.assign(this, { buttons: 0, at: null, fingers: new Map(), held: new Set(), printed: new Map() });
        // The size in the screen's own pixels, which rounding only comes near to.
        this.sizes = new ResizeObserver(([it]) => {
            const box = it.devicePixelContentBoxSize?.[0];
            this.box = box ? [box.inlineSize, box.blockSize, devicePixelRatio] : null;
        });
        try { this.sizes.observe(canvas, { box: "device-pixel-content-box" }); } catch { this.sizes.observe(canvas); }
        if (!live) return;
        canvas.style.touchAction = "none";
        this.pads = new Pads(this);
        if (!document.hasFocus()) this.put(EVENT.FOCUS, 0);
        this.hear_pointer();
        this.hear_keys();
        this.make_field();
        this.on(document, "pointerlockchange", () => this.put(EVENT.CAPTURE, this.captured() ? 1 : 0));
        this.on(document, "fullscreenchange", () => this.put(EVENT.FULLSCREEN, document.fullscreenElement ? 1 : 0));
    }

    on(where, name, what) { where.addEventListener(name, what, { signal: this.off.signal, passive: false }); }
    captured() { return document.pointerLockElement === this.canvas; }

    put(kind, ...words) { this.parts.push([kind, words.length, ...words]); }
    add(words) { this.parts.push(words); }

    // `head`, then bytes behind their length.
    packed(kind, head, bytes) {
        const long = Math.ceil(bytes.length / 4), out = new Uint32Array(3 + head.length + long);
        out.set([kind, head.length + 1 + long, ...head, bytes.length]);
        new Uint8Array(out.buffer).set(bytes, (3 + head.length) * 4);
        return out;
    }

    bring(kind, head, bytes) { this.add(this.packed(kind, head, bytes)); }
    text(kind, head, text) { this.bring(kind, head, new TextEncoder().encode(text)); }

    // Draws at this size whatever the page has.
    resize(width, height) { this.fixed = [width, height]; }

    // The words of the event of a frame: its size, the seconds it stands for, and the density.
    frame(seconds) {
        const dense = devicePixelRatio, canvas = this.canvas;
        const [width, height] = (this.fixed ?? (this.box?.[2] === dense ? this.box : [canvas.clientWidth * dense, canvas.clientHeight * dense]))
            .map(side => Math.max(1, Math.min(this.most, Math.round(side))));
        if (canvas.width !== width) canvas.width = width;
        if (canvas.height !== height) canvas.height = height;
        return [width, height, bits(seconds), bits(dense)];
    }

    // The events since the last call, with the frame's own first.
    take(seconds, times) {
        const frame = [EVENT.FRAME, 4, ...this.frame(seconds)];
        if (this.live) {
            this.pads.look();
            frame.push(EVENT.TIMES, 6, ...reals(times.program, times.play, times.wait, times.refresh, times.sound), times.gaps);
        }
        const parts = [frame, ...this.parts], all = new Uint32Array(parts.reduce((sum, p) => sum + p.length, 0));
        let at = 0;
        for (const p of parts) {
            all.set(p, at);
            at += p.length;
        }
        this.parts = [];
        return all;
    }

    // From the page's units to pixels of the picture.
    place(e) {
        const box = this.canvas.getBoundingClientRect(), dense = this.canvas.width / box.width;
        return [(e.clientX - box.left) * dense, (e.clientY - box.top) * dense];
    }

    hear_pointer() {
        const canvas = this.canvas;
        const mouse = e => {
            const at = this.place(e);
            if (this.captured()) {
                if (e.movementX || e.movementY) this.put(EVENT.MOVE, ...reals(...this.at ?? at, e.movementX, e.movementY));
            } else if (at.join() !== this.at?.join()) {
                const from = this.at ?? at;
                this.at = at;
                this.put(EVENT.MOVE, ...reals(...at, at[0] - from[0], at[1] - from[1]));
            }
            // A second button that goes down tells only of a move. Browsers order the bits left,
            // right, middle.
            [1, 4, 2, 8, 16].forEach((bit, button) => {
                if ((e.buttons ^ this.buttons) & bit) this.put(EVENT.BUTTON, button, e.buttons & bit ? 1 : 0);
            });
            this.buttons = e.buttons;
        };
        const touch = (e, phase) => {
            let finger = this.fingers.get(e.pointerId);
            if (phase === 0) {
                finger = 0;
                while ([...this.fingers.values()].includes(finger)) finger++;
                this.fingers.set(e.pointerId, finger);
            }
            if (finger === undefined) return;
            this.put(EVENT.TOUCH, finger, phase, ...reals(...this.place(e)));
            if (phase === 2) this.fingers.delete(e.pointerId);
        };
        const either = phase => e => { if (e.pointerType === "touch") touch(e, phase); else mouse(e); };
        this.on(canvas, "pointermove", either(1));
        this.on(canvas, "pointerup", either(2));
        this.on(canvas, "pointercancel", either(2));
        this.on(canvas, "pointerdown", e => {
            // Else a tap comes again as a click of the mouse.
            if (e.pointerType === "touch") e.preventDefault();
            if (!this.captured()) canvas.setPointerCapture(e.pointerId);
            either(0)(e);
        });
        this.on(canvas, "mousedown", e => {
            // The hidden field keeps the keys, and the middle button does not scroll.
            e.preventDefault();
            if (this.field.on) this.field.focus(); else window.focus();
        });
        // Back and forward are the program's, not the page's.
        for (const name of ["mouseup", "auxclick"]) this.on(canvas, name, e => { if (e.button > 0) e.preventDefault(); });
        this.on(canvas, "contextmenu", e => e.preventDefault());
        this.on(canvas, "wheel", e => {
            e.preventDefault();
            const { deltaMode, deltaX, deltaY, wheelDeltaX = 0, wheelDeltaY = 0 } = e;
            // Notches of a wheel count 120 each. Touchpads give thrice their pixels in the same place.
            const smooth = deltaMode === 0 && wheelDeltaY === -3 * deltaY && wheelDeltaX === -3 * deltaX;
            const whole = !smooth && (wheelDeltaX || wheelDeltaY) && wheelDeltaX % 120 === 0 && wheelDeltaY % 120 === 0;
            const notch = deltaMode === 0 ? 100 : deltaMode === 1 ? 3 : 1;
            this.put(EVENT.WHEEL, ...whole ? reals(-wheelDeltaX / 120, wheelDeltaY / 120) : reals(deltaX / notch, -deltaY / notch));
        });
    }

    hear_keys() {
        this.on(window, "keydown", e => this.press(e));
        this.on(window, "keyup", e => {
            const usage = KEYS.get(e.code);
            if (usage === undefined) return;
            // A menu of the browser's opens when Alt is let go.
            if (e.key === "Alt") e.preventDefault();
            this.release(usage);
            // macOS does not tell when others are let go while Command is down.
            if (META.includes(usage)) for (const other of [...this.held]) if (other < 224) this.release(other);
        });
        this.on(window, "blur", () => {
            this.held.clear();
            this.fingers.clear();
            this.buttons = 0;
            this.put(EVENT.FOCUS, 0);
        });
        this.on(window, "focus", () => {
            this.put(EVENT.FOCUS, 1);
            this.ask_layout();
        });
        this.on(document, "paste", e => {
            e.preventDefault();
            const text = e.clipboardData.getData("text/plain");
            if (text) this.text(EVENT.PASTE, [], text);
        });
        this.ask_layout();
    }

    press(e) {
        const usage = KEYS.get(e.code);
        // An input method has these.
        if (usage === undefined || e.isComposing || e.keyCode === 229) return;
        this.put(EVENT.KEY, usage, this.held.has(usage) ? 2 : 1);
        this.held.add(usage);
        this.learn(e, usage);
        const shortcut = (e.ctrlKey || e.metaKey) && !e.getModifierState("AltGraph");
        // The page stays still. The browser keeps its shortcuts, but for those that open something
        // over the picture when Control is held in play.
        const opens = e.ctrlKey && !e.metaKey && /^Key[ABDEFGHOPSU]$/.test(e.code);
        const types = this.field.on && ([...e.key].length === 1 || e.key === "Dead");
        if (!types && !/^F\d/.test(e.code) && (!shortcut || opens) && !(e.shiftKey && e.code === "Insert")) e.preventDefault();
    }

    release(usage) { if (this.held.delete(usage)) this.put(EVENT.KEY, usage, 0); }

    tap(usage) {
        this.put(EVENT.KEY, usage, 1);
        this.put(EVENT.KEY, usage, 0);
    }

    print(usage, text) {
        const label = text.trim().toUpperCase();
        if (!label || this.printed.get(usage) === label) return;
        this.printed.set(usage, label);
        this.text(EVENT.PRINTED, [usage], label);
    }

    // Chromium tells what the layout prints; elsewhere each key shows it when it is first pressed.
    ask_layout() {
        navigator.keyboard?.getLayoutMap?.().then(all => {
            for (const [code, text] of all) if (KEYS.has(code)) this.print(KEYS.get(code), text);
        }, () => {});
    }

    learn(e, usage) {
        if ([...e.key].length !== 1 || e.ctrlKey || e.altKey || e.metaKey || e.code.startsWith("Numpad")) return;
        if (!e.shiftKey || e.key.toLowerCase() !== e.key.toUpperCase()) this.print(usage, e.key);
    }

    // A field that nobody sees takes what is typed, so that dead keys, input methods and the
    // keyboards of phones work.
    make_field() {
        const field = document.createElement("textarea");
        for (const [name, value] of Object.entries({ autocomplete: "off", autocorrect: "off", autocapitalize: "off", spellcheck: "false", tabindex: "-1", "aria-label": "Text" })) field.setAttribute(name, value);
        // Phones zoom in on smaller letters.
        field.style.cssText = "position:absolute;opacity:0;pointer-events:none;border:0;padding:0;resize:none;overflow:hidden;font-size:16px;white-space:pre";
        field.on = false;
        this.field = field;
        const reset = () => {
            field.value = FILLER;
            field.setSelectionRange(FILLER.length, FILLER.length);
        };
        const drain = () => {
            const value = field.value;
            reset();
            for (let i = value.length; i < FILLER.length; i++) this.tap(BACKSPACE);
            const text = value.slice(FILLER.length);
            if (text.replaceAll("\n", "")) this.text(EVENT.TEXT, [], text.replaceAll("\n", ""));
            if (text.includes("\n")) this.tap(ENTER);
        };
        let composing = false;
        this.on(field, "compositionstart", () => { composing = true; });
        this.on(field, "input", () => {
            if (!composing) return drain();
            const long = text => new TextEncoder().encode(text).length;
            const caret = [field.selectionStart, field.selectionEnd].map(at => long(field.value.slice(FILLER.length, at)));
            this.text(EVENT.COMPOSING, caret, field.value.slice(FILLER.length));
        });
        this.on(field, "compositionend", () => {
            composing = false;
            this.text(EVENT.COMPOSING, [0, 0], "");
            drain();
        });
        this.reset = () => {
            composing = false;
            reset();
        };
        // Phones open their keyboard only within a touch.
        for (const name of ["pointerup", "touchend"]) this.on(window, name, () => { if (field.on) field.focus({ preventScroll: true }); });
    }

    // Begins or ends typing at a box, in pixels of the picture.
    typing(on, x, y, width, height) {
        const field = this.field;
        const was = field.on;
        field.on = on;
        if (!on) {
            field.blur();
            field.remove();
            return;
        }
        // Next to the canvas, so that it is there in fullscreen as well.
        if (!field.isConnected) this.canvas.after(field);
        const box = this.canvas.getBoundingClientRect(), dense = this.canvas.width / box.width;
        const from = field.offsetParent?.getBoundingClientRect() ?? { left: -scrollX, top: -scrollY };
        Object.assign(field.style, { left: `${box.left - from.left + x / dense}px`, top: `${box.top - from.top + y / dense}px`,
            width: `${width / dense}px`, height: `${height / dense}px` });
        if (!was) this.reset();
        field.focus({ preventScroll: true });
    }

    close() {
        this.off.abort();
        this.sizes.disconnect();
        this.field?.remove();
    }
}
