// Runs a program's module in a page: gathers what the player does, and does what the program asks.
// `app/input.blood` says what events hold, and `app/requests.blood` what a program asks for.
import { Player } from "./play.js";

// The USB HID usages of the keys, by the names browsers give their places.
const KEYS = new Map();
[..."ABCDEFGHIJKLMNOPQRSTUVWXYZ"].forEach((c, i) => KEYS.set(`Key${c}`, 4 + i));
[..."1234567890"].forEach((c, i) => { KEYS.set(`Digit${c}`, 30 + i); KEYS.set(`Numpad${c}`, 89 + i); });
["Enter", "Escape", "Backspace", "Tab", "Space", "Minus", "Equal", "BracketLeft", "BracketRight", "Backslash", "IntlHash",
    "Semicolon", "Quote", "Backquote", "Comma", "Period", "Slash", "CapsLock"].forEach((c, i) => KEYS.set(c, 40 + i));
for (let i = 1; i <= 12; i++) KEYS.set(`F${i}`, 57 + i);
["PrintScreen", "ScrollLock", "Pause", "Insert", "Home", "PageUp", "Delete", "End", "PageDown", "ArrowRight", "ArrowLeft",
    "ArrowDown", "ArrowUp", "NumLock", "NumpadDivide", "NumpadMultiply", "NumpadSubtract", "NumpadAdd", "NumpadEnter"]
    .forEach((c, i) => KEYS.set(c, 70 + i));
KEYS.set("NumpadDecimal", 99).set("IntlBackslash", 100);
["ControlLeft", "ShiftLeft", "AltLeft", "MetaLeft", "ControlRight", "ShiftRight", "AltRight", "MetaRight"]
    .forEach((c, i) => KEYS.set(c, 224 + i));

// Gathers the page's events, in the words of `artery.app.Input.read`.
class Events {
    constructor(canvas) {
        this.words = [];
        const dense = () => canvas.width / canvas.clientWidth;
        const move = e => this.real(4, e.offsetX * dense(), e.offsetY * dense(), e.movementX * dense(), e.movementY * dense());
        // Browsers count left, middle, right, back and forward, as the engine does.
        const button = down => e => { move(e); if (e.button >= 0 && e.button < 5) this.put(3, e.button, down); };
        canvas.addEventListener("pointermove", move);
        canvas.addEventListener("pointerdown", e => { canvas.setPointerCapture(e.pointerId); button(1)(e); });
        canvas.addEventListener("pointerup", button(0));
        canvas.addEventListener("contextmenu", e => e.preventDefault());
        canvas.addEventListener("wheel", e => {
            e.preventDefault();
            const notch = e.deltaMode === 0 ? 100 : 3;
            this.real(5, e.deltaX / notch, -e.deltaY / notch);
        }, { passive: false });
        const key = down => e => {
            const usage = KEYS.get(e.code);
            if (usage === undefined) return;
            if (!e.repeat) this.put(2, usage, down);
            // Keep the page still, but leave the browser its own shortcuts.
            if (!e.ctrlKey && !e.metaKey && !e.altKey && !/^F\d/.test(e.code)) e.preventDefault();
        };
        addEventListener("keydown", key(1));
        addEventListener("keyup", key(0));
        addEventListener("focus", () => this.put(10, 1));
        addEventListener("blur", () => this.put(10, 0));
    }

    put(kind, ...words) { this.words.push(kind, words.length, ...words); }
    real(kind, ...floats) { this.words.push(kind, floats.length, ...new Uint32Array(new Float32Array(floats).buffer)); }

    // Something a request brought: `head`, then the bytes and their length.
    bring(kind, head, bytes) {
        const padded = new Uint8Array(Math.ceil(bytes.length / 4) * 4);
        padded.set(bytes);
        const words = new Uint32Array(padded.buffer);
        this.words.push(kind, head.length + 1 + words.length, ...head, bytes.length);
        for (const w of words) this.words.push(w);
    }

    // The events since the last call, with the frame's own first.
    take(width, height, seconds, density) {
        const [s, d] = new Uint32Array(new Float32Array([seconds, density]).buffer);
        const all = [1, 4, width, height, s, d];
        for (const w of this.words) all.push(w);
        this.words = [];
        return all;
    }
}

// A program's module, with room to pass it words.
class Program {
    constructor(exports, features, soundRate) {
        this.e = exports;
        exports.__wasm_call_ctors?.();
        this.small = exports.blood_alloc(16, 16) >>> 0;
        this.rooms = [{ at: 0, size: 0 }, { at: 0, size: 0 }];
        this.call(exports.artery_start(features, soundRate, this.small));
        this.running = new BigUint64Array(exports.memory.buffer, this.small, 1)[0];
    }

    call(good) {
        if (good) return;
        const say = this.e.blood_last_trap_msg?.() >>> 0;
        let text = "";
        if (say) for (const b = new Uint8Array(this.e.memory.buffer), at = { i: say }; b[at.i]; at.i++) text += String.fromCharCode(b[at.i]);
        throw new Error(`the program stopped: ${text || "no reason given"}`);
    }

    // Memory in the module for `length` words, kept from frame to frame.
    room(i, length) {
        const room = this.rooms[i];
        if (length > room.size) {
            if (room.at) this.e.blood_free(room.at, room.size * 4);
            room.size = Math.ceil(length * 1.5);
            room.at = this.e.blood_alloc(room.size * 4, 16) >>> 0;
            if (!room.at) throw new Error("out of memory");
        }
        return room.at;
    }

    // The four parts of the next frame, good until the one after.
    frame(events) {
        const into = this.room(0, events.length);
        new Uint32Array(this.e.memory.buffer, into, events.length).set(events);
        this.call(this.e.artery_frame(this.running, into, events.length, this.small, 4));
        const lengths = Array.from(new Uint32Array(this.e.memory.buffer, this.small, 4));
        const total = lengths.reduce((a, b) => a + b);
        let at = this.room(1, total);
        this.call(this.e.artery_words(this.running, at, total));
        return lengths.map(length => {
            const part = new Uint32Array(this.e.memory.buffer, at, length);
            at += length * 4;
            return part;
        });
    }
}

// Does what a program asks for. What it brings back arrives with a later frame.
class Helper {
    constructor(events) {
        this.events = events;
        this.waiting = 0;
    }

    ask(words) {
        const bytes = new Uint8Array(words.buffer, words.byteOffset, words.byteLength);
        for (let at = 0; at < words.length; at += 2 + words[at + 1]) {
            const w = at + 2;
            if (words[at] === 1) {
                const path = new TextDecoder().decode(bytes.subarray((w + 2) * 4, (w + 2) * 4 + words[w + 1]));
                this.read(words[w], path);
            }
        }
    }

    async read(request, path) {
        this.waiting++;
        const answer = await fetch(`assets/${path}`);
        if (answer.ok) this.events.bring(12, [request, 1], new Uint8Array(await answer.arrayBuffer()));
        else this.events.put(12, request, 0, 0);
        this.waiting--;
    }
}

// Runs the module at `url` on `canvas`, and calls `shown` after the first picture. With `shot` it
// plays that many seconds, 60 steps each, waiting for each frame's files before the next, and stops.
export async function run(url, canvas, { shown = () => {}, shot = null } = {}) {
    if (!navigator.gpu) throw new Error("This browser has no WebGPU. Try a current Chrome, Edge, Safari or Firefox.");
    const adapter = await navigator.gpu.requestAdapter({ powerPreference: "high-performance" });
    if (!adapter) throw new Error("This browser found no graphics card it can use.");
    const packed = adapter.features.has("texture-compression-bc");
    const [device, module] = await Promise.all([
        adapter.requestDevice({ requiredFeatures: ["texture-compression-bc", "timestamp-query"].filter(f => adapter.features.has(f)) }),
        WebAssembly.instantiateStreaming(fetch(url), {})]);
    let broken = null;
    device.addEventListener("uncapturederror", e => { broken ??= e.error.message; });
    device.lost.then(e => { broken ??= `the graphics card was lost: ${e.message}`; });

    const player = new Player(device, canvas.getContext("webgpu"));
    const program = new Program(module.instance.exports, (packed ? 1 : 0) | (matchMedia("(pointer: coarse)").matches ? 2 : 0), 48000);
    const events = new Events(canvas), helper = new Helper(events);
    const step = seconds => {
        const dense = devicePixelRatio, most = device.limits.maxTextureDimension2D;
        const width = Math.max(1, Math.min(most, Math.round(canvas.clientWidth * dense)));
        const height = Math.max(1, Math.min(most, Math.round(canvas.clientHeight * dense)));
        if (canvas.width !== width) canvas.width = width;
        if (canvas.height !== height) canvas.height = height;
        for (const said of player.told.splice(0)) for (const w of said) events.words.push(w);
        const [making, drawing, freeing, asked] = program.frame(events.take(width, height, seconds, dense));
        helper.ask(asked.slice());
        player.play(making, drawing, freeing);
        if (broken) throw new Error(broken);
    };
    if (shot !== null) {
        for (let i = 0; i <= shot * 60; i++) {
            step(i === 0 ? 0 : 1 / 60);
            while (helper.waiting) await new Promise(done => setTimeout(done, 1));
        }
        shown();
        await device.queue.onSubmittedWorkDone();
        if (broken) throw new Error(broken);
        return;
    }
    await new Promise((_, stop) => {
        let last = null;
        const next = now => {
            try {
                // A stall, such as a hidden page, does not throw the world forward.
                step(last === null ? 0 : Math.min((now - last) / 1000, 0.1));
                if (last === null) shown();
                last = now;
                requestAnimationFrame(next);
            } catch (e) { stop(e); }
        };
        requestAnimationFrame(next);
    });
}
