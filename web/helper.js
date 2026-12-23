// Does what a program asks for. What it brings back arrives with a later frame.

import { real } from "./input.js";

// What went wrong, in words for the player.
export class Trouble extends Error {}

const ASK = { READ: 1, STORE: 2, RECALL: 3, CAPTURE: 4, FULLSCREEN: 5, QUIT: 6, RUMBLE: 7, COPY: 8, CURSOR: 9, TYPING: 10, CONNECT: 11, SEND: 12,
    HANG_UP: 13, FORGET: 14, VSYNC: 15, FRAME_LIMIT: 16, WINDOW_SIZE: 17, FAIL: 18, WATCH: 19 };
const CURSORS = ["default", "none", "pointer", "text", "crosshair", "move", "ew-resize", "ns-resize", "wait", "not-allowed"];

const settled = request => new Promise((done, failed) => {
    request.onsuccess = () => done(request.result);
    request.onerror = () => failed(request.error);
});

// What the program stores, in a database for each folder that pages come from.
class Saves {
    constructor() { this.last = Promise.resolve(); }

    async open() {
        const ask = indexedDB.open(`artery ${new URL(".", location.href).pathname}`, 1);
        ask.onupgradeneeded = () => ask.result.createObjectStore("saves");
        return settled(ask);
    }

    // Runs `work` on the store after all that was asked for before, and gives its answer once it is kept.
    do(mode, work) {
        const answer = this.last.then(async () => {
            this.base ??= await this.open();
            const deal = this.base.transaction("saves", mode, { durability: "strict" });
            const got = settled(work(deal.objectStore("saves")));
            await new Promise((done, failed) => {
                deal.oncomplete = done;
                deal.onabort = deal.onerror = () => failed(deal.error);
            });
            return got;
        });
        this.last = answer.catch(() => {});
        return answer;
    }
}

export class Helper {
    // A program that is not `live` gets its files and nothing else. Only a program that is asked to
    // watch gets its files looked at again.
    constructor(events, live, watch = false) {
        Object.assign(this, { events, live, canWatch: watch, waiting: 0, quit: false, limit: 0, own: new Set(), files: new Map(), saves: new Saves(), lines: new Map(), wanted: {},
            marks: new Map(), watched: new Map(), poll: 0, polling: false });
        // What browsers grant only on a click or a key is asked for again with the next.
        this.touched = () => { for (const again of Object.values(this.wanted)) again?.(); };
        if (live) for (const e of ["pointerup", "keyup"]) addEventListener(e, this.touched);
        // What was granted once is not asked for again when the player ends it.
        this.held = () => { if (document.pointerLockElement) this.wanted.capture = null; };
        this.filled = () => { if (document.fullscreenElement) this.wanted.fullscreen = null; };
        document.addEventListener("pointerlockchange", this.held);
        document.addEventListener("fullscreenchange", this.filled);
    }

    ask(words) {
        const bytes = new Uint8Array(words.buffer, words.byteOffset, words.byteLength);
        // The bytes whose length is word `at`, and where the words after them begin.
        const part = at => [bytes.slice((at + 1) * 4, (at + 1) * 4 + words[at]), at + 1 + Math.ceil(words[at] / 4)];
        const text = at => new TextDecoder().decode(part(at)[0]);
        for (let at = 0; at < words.length; at += 2 + words[at + 1]) {
            const w = at + 2, first = words[w];
            switch (words[at]) {
                case ASK.READ: this.own.add(first); this.read(first, text(w + 1)); continue;
                case ASK.QUIT: this.quit = true; continue;
                case ASK.FAIL: throw new Trouble(text(w));
                case ASK.RECALL: this.recall(first, text(w + 1)); continue;
                case ASK.WATCH: if (this.canWatch) this.watch(first, text(w + 1)); continue;
            }
            if (!this.live) continue;
            switch (words[at]) {
                case ASK.STORE: this.store(text(w), part(part(w)[1])[0]); break;
                case ASK.FORGET: this.saves.do("readwrite", s => s.delete(text(w))).catch(e => console.warn(e)); break;
                case ASK.CAPTURE: this.capture(first !== 0); break;
                case ASK.FULLSCREEN: this.fullscreen(first !== 0); break;
                case ASK.RUMBLE: this.rumble(first, real(words[w + 1]), real(words[w + 2]), real(words[w + 3])); break;
                case ASK.COPY: this.copy(text(w)); break;
                case ASK.CURSOR: this.events.canvas.style.cursor = CURSORS[first]; break;
                case ASK.TYPING: this.events.typing(first !== 0, ...[1, 2, 3, 4].map(i => real(words[w + i]))); break;
                case ASK.CONNECT: this.connect(first, text(w + 1)); break;
                case ASK.SEND: this.send(first, part(w + 1)[0]); break;
                case ASK.HANG_UP: this.lines.get(first)?.line.close(); break;
                case ASK.FRAME_LIMIT: this.limit = first ? 1000 / first : 0; break;
                // The browser always waits for the screen, and the page has its own size.
                case ASK.VSYNC: case ASK.WINDOW_SIZE: break;
                default: throw new Error(`the page does not know request ${words[at]}`);
            }
        }
    }

    // Passes on a file, or that there is none.
    bring(request, found) {
        const words = found ? this.events.packed(12, [request, 1], found) : [12, 3, request, 0, 0];
        if (this.live) this.events.add(words); else this.files.set(request, words);
    }

    // Passes on the files of a program that is not live, in the order in which it asked.
    deliver() {
        for (const [, words] of [...this.files].sort(([a], [b]) => a - b)) this.events.add(words);
        this.files.clear();
    }

    url(path) { return `assets/${path.split("/").map(encodeURIComponent).join("/")}`; }

    // What says whether a file changed, from what any static file server tells on HEAD.
    markOf(answer) {
        if (!answer.ok) return "missing";
        return [answer.headers.get("etag"), answer.headers.get("last-modified"), answer.headers.get("content-length")].join("|");
    }

    watch(request, path) {
        if (this.watched.has(request)) return;
        const url = this.url(path), known = this.marks.get(request);
        this.watched.set(request, { path, url, mark: known?.path === path ? known.mark : undefined });
        if (!this.poll) this.poll = setInterval(() => this.look(), 250);
    }

    // Asks the server about each watched file with HEAD, which every static file server answers.
    async look() {
        if (this.polling) return;
        this.polling = true;
        try {
            await Promise.all([...this.watched].map(async ([request, it]) => {
                if (it.mark === undefined) return;
                let mark;
                try {
                    mark = this.markOf(await fetch(it.url, { method: "HEAD", cache: "no-store" }));
                } catch { mark = "missing"; }
                if (mark === it.mark) return;
                it.mark = mark;
                this.marks.set(request, { path: it.path, url: it.url, mark });
                this.events.put(24, request);
            }));
        } finally {
            this.polling = false;
        }
    }

    async read(request, path) {
        this.waiting++;
        const url = this.url(path);
        try {
            const answer = await fetch(url, { cache: "no-store" });
            if (this.canWatch) {
                const mark = this.markOf(answer);
                this.marks.set(request, { path, url, mark });
                const it = this.watched.get(request);
                if (it && it.mark === undefined) it.mark = mark;
            }
            this.bring(request, answer.ok ? new Uint8Array(await answer.arrayBuffer()) : null);
        } catch (e) {
            console.warn(`${path} did not come: ${e.message}`);
            if (this.canWatch && this.watched.has(request)) this.watched.get(request).mark ??= "missing";
            this.bring(request, null);
        }
        this.waiting--;
    }

    async recall(request, name) {
        if (!this.live) {
            if (!this.events.replaying) this.bring(request, null);
            return;
        }
        this.waiting++;
        const found = await this.saves.do("readonly", s => s.get(name)).catch(e => console.warn(`${name} could not be recalled: ${e?.message}`));
        this.bring(request, found ?? null);
        this.waiting--;
    }

    store(name, bytes) {
        this.saves.do("readwrite", s => s.put(bytes, name)).catch(e => {
            console.warn(`${name} could not be stored: ${e?.message}`);
            this.events.bring(20, [], new TextEncoder().encode(name));
        });
    }

    // Does `what` now, and if the browser wants a click first, with the next.
    try(name, what) {
        const again = () => {
            this.wanted[name] = null;
            Promise.resolve().then(what).catch(() => { if (!this.wanted[name]) this.wanted[name] = again; });
        };
        again();
    }

    capture(on) {
        if (!on) {
            this.wanted.capture = null;
            if (document.pointerLockElement) document.exitPointerLock();
            return;
        }
        const canvas = this.events.canvas;
        // Movement as the mouse counts it, where the browser can.
        this.try("capture", () => canvas.requestPointerLock({ unadjustedMovement: true })
            ?.catch(e => { if (e.name === "NotSupportedError") return canvas.requestPointerLock(); throw e; }));
    }

    fullscreen(on) {
        if (!on) {
            this.wanted.fullscreen = null;
            if (document.fullscreenElement) document.exitFullscreen();
            return;
        }
        this.try("fullscreen", async () => {
            await this.events.canvas.parentElement.requestFullscreen({ navigationUI: "hide" });
            // Keys such as Control with W are the program's then. Holding Escape still ends it.
            navigator.keyboard?.lock?.().catch(() => {});
        });
    }

    rumble(pad, heavy, light, seconds) {
        const it = navigator.getGamepads()[pad], engine = it?.vibrationActuator;
        const [strongMagnitude, weakMagnitude, duration] = [Math.min(1, Math.max(0, heavy)), Math.min(1, Math.max(0, light)), Math.min(5000, Math.max(0, seconds * 1000))];
        if (engine?.playEffect) engine.playEffect("dual-rumble", { duration, strongMagnitude, weakMagnitude }).catch(() => {});
        else it?.hapticActuators?.[0]?.pulse(Math.max(strongMagnitude, weakMagnitude), duration);
    }

    copy(text) { this.try("copy", () => navigator.clipboard.writeText(text)); }

    connect(id, url) {
        let line;
        try { line = new WebSocket(url); } catch (e) {
            console.warn(e.message);
            this.events.put(14, id, 0);
            return;
        }
        line.binaryType = "arraybuffer";
        this.lines.set(id, { line, early: [] });
        line.onopen = () => {
            this.events.put(14, id, 1);
            for (const bytes of this.lines.get(id).early) line.send(bytes);
        };
        line.onmessage = ({ data }) => this.events.bring(13, [id], typeof data === "string" ? new TextEncoder().encode(data) : new Uint8Array(data));
        line.onclose = () => {
            this.lines.delete(id);
            this.events.put(14, id, 0);
        };
    }

    send(id, bytes) {
        const it = this.lines.get(id);
        if (!it) return;
        if (it.line.readyState === WebSocket.CONNECTING) it.early.push(bytes); else it.line.send(bytes);
    }

    close() {
        for (const e of ["pointerup", "keyup"]) removeEventListener(e, this.touched);
        document.removeEventListener("pointerlockchange", this.held);
        document.removeEventListener("fullscreenchange", this.filled);
        for (const { line } of this.lines.values()) line.close();
        if (this.poll) clearInterval(this.poll);
        this.poll = 0;
        this.watched.clear();
        if (document.pointerLockElement) document.exitPointerLock();
        if (document.fullscreenElement) document.exitFullscreen();
        this.events.canvas.style.cursor = "";
    }
}
