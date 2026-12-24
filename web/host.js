// Runs a program's module in a page: `input.js` gathers what the player does, `helper.js` does what
// the program asks, `sound.js` plays what it makes, and `play.js` its streams.
//
// `app/input.blood` says what events hold, and `app/requests.blood` what a program asks for.
import { Player } from "./play.js";
import { Events, real } from "./input.js";
import { Helper, Trouble } from "./helper.js";
import { Speakers, SOUND_RATE } from "./sound.js";

export { Trouble };

// A program's module, with room to pass it words.
class Program {
    constructor(exports, features) {
        this.e = exports;
        exports.__wasm_call_ctors?.();
        this.small = exports.blood_alloc(16, 16) >>> 0;
        this.rooms = [0, 1, 2].map(() => ({ at: 0, size: 0 }));
        this.call(exports.artery_start(features, SOUND_RATE, this.small));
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

    // The next samples, left and right in turn.
    sound(frames) {
        const at = this.room(2, frames * 2);
        this.call(this.e.artery_sound(this.running, at, frames * 2));
        return new Float32Array(this.e.memory.buffer, at, frames * 2).slice();
    }
}

// Turns the moments at which frames begin into the time that each stands for, as
// `desktop/pace.blood` does. The screen's rate is learned from the frames themselves.
class Pacer {
    constructor() {
        this.last = null;
        this.owed = 0;
        this.gaps = [];
        this.refresh = 0;
    }

    step(now, limited) {
        const past = this.last === null ? 0 : (now - this.last) / 1000;
        this.last = now;
        if (past >= 0.1) {
            this.owed = 0;
            return 0.1;
        }
        if (past > 0 && !limited) this.gaps.push(past);
        if (this.gaps.length > 60) this.gaps.shift();
        if (this.gaps.length > 20 && this.gaps.length % 10 === 0) {
            const sorted = this.gaps.slice().sort((a, b) => a - b), some = sorted.slice(Math.floor(sorted.length * 0.3), Math.ceil(sorted.length * 0.7));
            this.refresh = some.length / some.reduce((a, b) => a + b);
        }
        const period = 1 / this.refresh, pictures = Math.round(past / period);
        if (!this.refresh || past === 0 || limited) return past;
        if (pictures === 0 || (Math.abs(past / period - pictures) > 0.35 && Math.abs(this.owed) > period * 0.5)) {
            const whole = past + this.owed;
            this.owed = 0;
            return Math.max(whole, 0);
        }
        this.owed += past - pictures * period;
        const back = this.owed * 0.05;
        this.owed -= back;
        return pictures * period + back;
    }
}

// A run kept as the events of its frames, in the form that `desktop/recording.blood` describes.
const MARK = 0x52545241, VERSION = 1, AGAIN = 2, FRAME = 1, FILE = 12;

class Recording {
    constructor(all) {
        this.words = all;
        this.at = 4;
    }

    static begin(features) { return new Recording([MARK, VERSION, features, SOUND_RATE]); }

    static read(bytes) {
        if (bytes.byteLength % 4 || bytes.byteLength < 16) return null;
        const all = new Uint32Array(bytes);
        let at = 4;
        while (at < all.length) at += 1 + all[at];
        return all[0] === MARK && all[1] === VERSION && at === all.length ? new Recording(all) : null;
    }

    add(events, own) {
        const start = this.words.length;
        this.words.push(0);
        for (let at = 0; at < events.length; at += 2 + events[at + 1]) {
            if (events[at] === FILE && own.has(events[at + 2])) this.words.push(FILE, 2, events[at + 2], AGAIN);
            else for (let i = at; i < at + 2 + events[at + 1]; i++) this.words.push(events[i]);
        }
        this.words[start] = this.words.length - start - 1;
    }

    // The next frame's events, with the files that came in their places, `null` at the end, or the
    // number of a file that is still to come.
    next(files) {
        if (this.at >= this.words.length) return null;
        const out = [], end = this.at + 1 + this.words[this.at];
        for (let at = this.at + 1; at < end; at += 2 + this.words[at + 1]) {
            if (this.words[at] === FILE && this.words[at + 1] === 2) {
                const file = files.get(this.words[at + 2]);
                if (!file) return this.words[at + 2];
                for (const w of file) out.push(w);
            } else for (let i = at; i < at + 2 + this.words[at + 1]; i++) out.push(this.words[i]);
        }
        this.at = end;
        return out;
    }
}

// The module's code, telling `progress` which share of it is here.
async function load(url, progress) {
    const answer = await fetch(url);
    if (!answer.ok) throw new Trouble(`The program ${url} is not there (${answer.status}).`);
    const size = Number(answer.headers.get("content-length"));
    let come = 0;
    const counted = answer.body.pipeThrough(new TransformStream({
        transform(part, out) {
            come += part.length;
            // Packed files are longer than they say.
            progress(size >= come ? come / size : null);
            out.enqueue(part);
        },
    }));
    const headers = { "content-type": "application/wasm" };
    return WebAssembly.instantiateStreaming(new Response(counted, { headers }), {});
}

const NO_GPU = "This browser cannot draw it yet.\n\nIt needs WebGPU, which current versions of Chrome, Edge, Safari and Firefox have. "
    + "If yours is one of them, look whether graphics acceleration is turned on in its settings.";

// Runs the module at `url` on `canvas` until the program quits.
//
// `progress` gets the share of the module that has come, or null when that is not known, and `shown`
// is called after the first picture. `shot` plays that many seconds, 60 steps each, waiting for each
// frame's files before the next, and stops; nothing is recalled or stored. `replay` is the address
// of a recording to play instead of what the player does. With `record`, `run.recording()` gives
// what has been played so far, for a file.
export async function run(url, canvas, { shown = () => {}, progress = () => {}, shot = null, replay = null, record = false, option = "" } = {}) {
    if (!navigator.gpu) throw new Trouble(isSecureContext ? NO_GPU : "Browsers let pages draw only when they come over https, or from this machine as localhost.");
    const adapter = await navigator.gpu.requestAdapter({ powerPreference: "high-performance" });
    if (!adapter) throw new Trouble(NO_GPU);
    const packed = adapter.features.has("texture-compression-bc");
    const [device, module, again] = await Promise.all([
        adapter.requestDevice({ requiredFeatures: ["texture-compression-bc", "timestamp-query"].filter(f => adapter.features.has(f)) }),
        load(url, progress), replay && fetch(replay).then(a => a.arrayBuffer())]);
    let broken = null;
    device.addEventListener("uncapturederror", e => { broken ??= new Error(e.error.message); });
    device.lost.then(e => { broken ??= new Trouble(`The graphics card was lost, as when its driver starts anew. Load the page again to go on.\n\n${e.message}`); });

    const played = again && Recording.read(again);
    if (again && !played) throw new Trouble(`${replay} is no recording of this version.`);
    const features = played ? played.words[2] : (packed ? 1 : 0) | (matchMedia("(pointer: coarse)").matches ? 2 : 0) | (shot !== null ? 4 : 0) | 8;
    const kept = record ? Recording.begin(features) : null;
    run.recording = () => new Blob([new Uint32Array(kept.words)]);

    const player = new Player(device, canvas.getContext("webgpu"));
    const program = new Program(module.instance.exports, features);
    const live = shot === null && !played;
    const events = new Events(canvas, live, device.limits.maxTextureDimension2D), helper = new Helper(events, live, live && !record);
    events.replaying = !!played;
    const times = { program: 0, play: 0, wait: 0 };

    // The events of the next frame, or null when there are no more. `wait` lasts until files come.
    const gather = async (seconds, wait) => {
        if (!played) return events.take(seconds, times);
        for (;;) {
            const next = played.next(helper.files);
            if (!Array.isArray(next)) {
                if (next === null) return null;
                if (!helper.own.has(next)) throw new Error(`the recording has file ${next}, which the program did not ask for`);
                await wait();
                continue;
            }
            if (next[0] === FRAME && shot !== null) events.resize(next[2], next[3]);
            else if (next[0] === FRAME) [next[2], next[3], , next[5]] = events.frame(0);
            return next;
        }
    };
    // What the GPU said since the last frame is for the program's next one.
    const hearGpu = () => {
        const said = player.told.splice(0);
        if (!played) for (const words of said) events.add(words);
    };
    const step = (now, all) => {
        kept?.add(all, helper.own);
        const [making, drawing, freeing, asked] = program.frame(all);
        const made = performance.now();
        helper.ask(asked.slice());
        player.play(making, drawing, freeing);
        times.program = (made - now) / 1000;
        times.play = (performance.now() - made) / 1000;
        if (broken) throw broken;
    };

    if (shot !== null) {
        const wait = () => new Promise(done => setTimeout(done, 1));
        const encoder = new TextEncoder();
        const with_option = (all, text) => {
            const bytes = encoder.encode(text), words = [];
            for (let at = 0; at < bytes.length; at += 4) {
                let word = 0;
                for (let k = 0; k < 4 && at + k < bytes.length; k++) word |= bytes[at + k] << (k * 8);
                words.push(word >>> 0);
            }
            return [...all, 26, 1 + words.length, bytes.length, ...words];
        };
        for (let i = 0; i <= shot * 60 && !helper.quit; i++) {
            hearGpu();
            let all = await gather(i === 0 ? 0 : 1 / 60, wait);
            if (!all) break;
            if (i === 0 && option) all = with_option(all, option);
            step(performance.now(), all);
            while (helper.waiting) await wait();
            if (!played) helper.deliver();
        }
        // Take in checks that answered after the last frame, without moving the clock on.
        for (let tries = 0; !played && tries < 240 && (player.checking > 0 || player.told.length > 0); tries++) {
            if (player.checking > 0) { await wait(); continue; }
            hearGpu();
            const all = await gather(0, wait);
            if (!all) break;
            step(performance.now(), all);
            while (helper.waiting) await wait();
            helper.deliver();
        }
        shown();
        await device.queue.onSubmittedWorkDone();
        if (broken) throw broken;
        return;
    }

    const pacer = new Pacer(), speakers = new Speakers(program);
    const picture = () => new Promise(done => requestAnimationFrame(done));
    let began = 0, first = true;
    try {
        while (!helper.quit) {
            const waiting = performance.now();
            // A replay goes at the pace of the recording, and a limit about as fast as the screen is none.
            const least = played ? played.at < played.words.length ? real(played.words[played.at + 5]) * 1000 : 0 : helper.limit;
            const free = !played && least * pacer.refresh < 1030;
            let now;
            do now = await picture(); while (!free && now < began + least - 2);
            hearGpu();
            // Before the clock is read, so that a wait for files is no part of it.
            const all = await gather(free ? pacer.step(now, false) : pacer.step(now, true), picture);
            if (!all) break;
            began = !free && now < began + least * 2 ? began + least : now;
            const start = performance.now();
            Object.assign(times, { wait: Math.max(0, start - waiting) / 1000, refresh: pacer.refresh, sound: speakers.late, gaps: speakers.gaps });
            speakers.fill();
            step(start, all);
            speakers.fill();
            if (first) shown();
            first = false;
        }
    } finally {
        speakers.close();
        helper.close();
        events.close();
    }
}
