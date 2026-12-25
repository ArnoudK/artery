// Does what a program asks for. What it brings back arrives with a later frame.

import { real } from "./input.js";

// What went wrong, in words for the player.
export class Trouble extends Error {}

const ASK = { READ: 1, STORE: 2, RECALL: 3, CAPTURE: 4, FULLSCREEN: 5, QUIT: 6, RUMBLE: 7, COPY: 8, CURSOR: 9, TYPING: 10, CONNECT: 11, SEND: 12,
    HANG_UP: 13, FORGET: 14, VSYNC: 15, FRAME_LIMIT: 16, WINDOW_SIZE: 17, FAIL: 18, WATCH: 19, LIST: 20, WRITE: 21, MOVE: 22, REMOVE: 23,
    PICK_FOLDER: 24, IMPORT_ZIP: 25, EXPORT_ZIP: 26, FOLDERS: 27, OPEN_PROJECT: 28 };

const UTF8 = new TextEncoder(), FROM_UTF8 = new TextDecoder();
const resultBytes = (ok, text) => new Uint8Array([ok ? 0 : 1, ...UTF8.encode(text)]);
function markOf(bytes) {
    let h = 0xcbf29ce484222325n;
    for (const b of bytes) h = BigInt.asUintN(64, (h ^ BigInt(b)) * 0x100000001b3n);
    return h;
}
function validRel(path, allowEmpty) {
    if (!path.length) return allowEmpty;
    if (path.startsWith("/") || path.endsWith("/") || path.includes("\\") || path.includes(":")) return false;
    return path.split("/").every(p => p.length && p !== "." && p !== "..");
}
function crc32(bytes) {
    let c = 0xFFFFFFFF;
    for (let i = 0; i < bytes.length; i++) {
        c ^= bytes[i];
        for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (0xEDB88320 & -(c & 1));
    }
    return (c ^ 0xFFFFFFFF) >>> 0;
}
function zipWrite(entries) {
    const chunks = [], central = [];
    let at = 0;
    for (const { path, bytes } of entries) {
        const name = UTF8.encode(path), crc = crc32(bytes), len = bytes.length;
        const lh = new Uint8Array(30 + name.length), dv = new DataView(lh.buffer);
        dv.setUint32(0, 0x04034b50, true); dv.setUint16(4, 20, true); dv.setUint16(6, 0, true);
        dv.setUint32(14, crc, true); dv.setUint32(18, len, true); dv.setUint32(22, len, true); dv.setUint16(26, name.length, true);
        lh.set(name, 30);
        chunks.push(lh, bytes);
        const ch = new Uint8Array(46 + name.length), cv = new DataView(ch.buffer);
        cv.setUint32(0, 0x02014b50, true); cv.setUint16(4, 20, true); cv.setUint16(6, 20, true); cv.setUint32(16, crc, true);
        cv.setUint32(20, len, true); cv.setUint32(24, len, true); cv.setUint16(28, name.length, true); cv.setUint32(42, at, true);
        ch.set(name, 46);
        central.push(ch);
        at += lh.length + len;
    }
    const cd = central.reduce((n, c) => n + c.length, 0);
    const end = new Uint8Array(22), ev = new DataView(end.buffer);
    ev.setUint32(0, 0x06054b50, true); ev.setUint16(8, entries.length, true); ev.setUint16(10, entries.length, true);
    ev.setUint32(12, cd, true); ev.setUint32(16, at, true);
    const total = at + cd + 22, out = new Uint8Array(total);
    let pos = 0;
    for (const c of chunks) { out.set(c, pos); pos += c.length; }
    for (const c of central) { out.set(c, pos); pos += c.length; }
    out.set(end, pos);
    return out;
}
// The files of a zip, or null when it is none that can be read.
async function zipRead(bytes) {
    const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    let eocd = bytes.length - 22;
    while (eocd >= 0 && dv.getUint32(eocd, true) !== 0x06054b50) eocd--;
    if (eocd < 0) return null;
    const count = dv.getUint16(eocd + 10, true), dir = dv.getUint32(eocd + 16, true);
    const out = [];
    let at = dir;
    for (let i = 0; i < count; i++) {
        if (dv.getUint32(at, true) !== 0x02014b50) return null;
        const method = dv.getUint16(at + 10, true), comp = dv.getUint32(at + 20, true), nameLen = dv.getUint16(at + 28, true);
        const extra = dv.getUint16(at + 30, true), comment = dv.getUint16(at + 32, true), head = dv.getUint32(at + 42, true);
        const path = FROM_UTF8.decode(bytes.slice(at + 46, at + 46 + nameLen));
        if (!path.endsWith("/")) {
            if (method !== 0 && method !== 8) return null;
            const nl = dv.getUint16(head + 26, true), ex = dv.getUint16(head + 28, true);
            const start = head + 30 + nl + ex;
            const packed = bytes.slice(start, start + comp);
            out.push({ path, bytes: method === 0 ? packed
                : new Uint8Array(await new Response(new Blob([packed]).stream().pipeThrough(new DecompressionStream("deflate-raw"))).arrayBuffer()) });
        }
        at += 46 + nameLen + extra + comment;
    }
    return out;
}

class Project {
    constructor(helper) {
        this.h = helper; this.dir = null; this.mode = "private store";
        this.ready = this.init();
    }
    async init() {
        try {
            const h = await this.h.saves.get("project-handle");
            if (h && await h.queryPermission({ mode: "readwrite" }) === "granted") { this.dir = h; this.mode = "folder"; }
        } catch {}
        if (!this.dir) {
            try {
                // A store with nothing in it begins with the project that the page brings, all of it or nothing.
                if (!(await this.h.saves.allKeys()).some(k => typeof k === "string" && k.startsWith("project:"))) {
                    const r = await fetch("assets/project.zip");
                    if (r.ok) {
                        const entries = await zipRead(new Uint8Array(await r.arrayBuffer()));
                        if (!entries?.length) throw new Error("it is not a zip that can be read");
                        await this.h.saves.do("readwrite", s => entries.map(e => s.put({ bytes: e.bytes, changed: Date.now() }, "project:" + e.path)).pop());
                    }
                }
            } catch (e) { console.warn(`assets/project.zip was not taken in: ${e.message}`); }
        }
    }
    async privatePut(path, bytes, force) {
        await this.h.saves.put("project:" + path, { bytes, changed: Date.now() });
    }
    async privateGet(path) { const v = await this.h.saves.get("project:" + path); return v ? new Uint8Array(v.bytes) : null; }
    async fileHandle(path, create) {
        if (!validRel(path, false)) return null;
        const parts = path.split("/");
        let dir = this.dir;
        for (let i = 0; i < parts.length - 1; i++) dir = await dir.getDirectoryHandle(parts[i], { create });
        return dir.getFileHandle(parts[parts.length - 1], { create });
    }
    async read(path) {
        await this.ready;
        if (!validRel(path, false)) return null;
        try {
            if (this.dir) {
                const fh = await this.fileHandle(path, false);
                if (!fh) return null;
                return new Uint8Array(await (await fh.getFile()).arrayBuffer());
            }
            return await this.privateGet(path);
        } catch { return null; }
    }
    async list(path) {
        await this.ready;
        if (!validRel(path, true)) return [false, "only paths within the project, with no links, may be listed"];
        const entries = [];
        if (this.dir) {
            try {
                let start = this.dir;
                if (path) for (const p of path.split("/")) start = await start.getDirectoryHandle(p);
                const walk = async (dir, rel) => {
                    for await (const h of dir.values()) {
                        const p = rel ? rel + "/" + h.name : h.name;
                        if (h.kind === "directory") {
                            entries.push({ name: h.name, path: p, folder: true, size: 0, changed: 0 });
                            await walk(h, p);
                        } else {
                            const f = await h.getFile();
                            entries.push({ name: h.name, path: p, folder: false, size: f.size, changed: f.lastModified });
                        }
                    }
                };
                await walk(start, path);
            } catch (e) { return [false, "that folder could not be listed"]; }
            return [true, JSON.stringify({ mode: "folder", root: this.dir.name, entries })];
        }
        const keys = await this.h.saves.allKeys();
        for (const k of keys) {
            if (typeof k !== "string" || !k.startsWith("project:")) continue;
            const p = k.slice(8);
            if (path && !p.startsWith(path + "/")) continue;
            const v = await this.h.saves.get(k);
            const name = p.split("/").pop();
            entries.push({ name, path: p, folder: false, size: v.bytes.length, changed: v.changed });
        }
        return [true, JSON.stringify({ mode: "private store", root: "", entries })];
    }
    async write(path, bytes, force, hasExpected, expected) {
        await this.ready;
        if (!validRel(path, false)) return [false, "only paths within the project, with no links, may be written"];
        let cur = null;
        try { cur = await this.read(path); } catch {}
        if (cur) {
            if (!force) {
                if (hasExpected) {
                    if (markOf(cur) !== expected) return [false, "the file changed since it was read"];
                } else return [false, "the file is already there"];
            }
        }
        try {
            if (this.dir) {
                const fh = await this.fileHandle(path, true);
                if (!fh) return [false, "only paths within the project, with no links, may be written"];
                const w = await fh.createWritable();
                await w.write(bytes); await w.close();
            } else await this.privatePut(path, bytes, force);
            return [true, ""];
        } catch { return [false, "the file could not be written"]; }
    }
    async move(from, to, force) {
        await this.ready;
        if (!validRel(from, false) || !validRel(to, false)) return [false, "only paths within the project may be moved"];
        const src = await this.read(from);
        if (!src) return [false, "the file to move is not there"];
        const dst = await this.read(to);
        if (dst && !force) return [false, "the destination is already there"];
        try {
            if (this.dir) {
                let parent = this.dir;
                const parts = from.split("/");
                for (let i = 0; i < parts.length - 1; i++) parent = await parent.getDirectoryHandle(parts[i]);
                const dest = await this.fileHandle(to, true);
                const w = await dest.createWritable(); await w.write(src); await w.close();
                await parent.removeEntry(parts[parts.length - 1]);
            } else {
                await this.privatePut(to, src, true);
                await this.h.saves.del("project:" + from);
            }
            return [true, ""];
        } catch { return [false, "the file could not be moved"]; }
    }
    async remove(path) {
        await this.ready;
        if (!validRel(path, false)) return [false, "only paths within the project may be removed"];
        try {
            if (this.dir) {
                let parent = this.dir; const parts = path.split("/");
                for (let i = 0; i < parts.length - 1; i++) parent = await parent.getDirectoryHandle(parts[i]);
                await parent.removeEntry(parts[parts.length - 1]);
            } else {
                if (!await this.privateGet(path)) return [false, "the file to remove is not there"];
                await this.h.saves.del("project:" + path);
            }
            return [true, ""];
        } catch { return [false, "the file could not be removed"]; }
    }
    // Lets the player pick a project's folder. The program then starts anew on it.
    async pickFolder() {
        if (!window.showDirectoryPicker) {
            alert("This browser cannot open a folder of this machine. Chrome and Edge can. Here a project comes in as a zip, with Import in the files panel.");
            return;
        }
        let h;
        try { h = await window.showDirectoryPicker({ mode: "readwrite" }); } catch (e) {
            if (e.name !== "AbortError") alert(`The folder could not be opened: ${e.message}`);
            return;
        }
        await this.h.saves.put("project-handle", h);
        this.h.again = this.h.quit = true;
    }
    async importZip() {
        try {
            const input = document.createElement("input");
            input.type = "file"; input.multiple = true;
            input.onchange = async () => {
                const picked = input.files; if (!picked || !picked.length) return;
                await this.ready;
                const files = [], faults = [];
                for (const f of picked) {
                    const bytes = new Uint8Array(await f.arrayBuffer());
                    if (!f.name.toLowerCase().endsWith(".zip")) { files.push({ path: f.name, bytes }); continue; }
                    const entries = await zipRead(bytes).catch(() => null);
                    if (entries) files.push(...entries); else faults.push(`${f.name}: not a zip that can be read`);
                }
                const there = [];
                for (const e of files) if (validRel(e.path, false) && await this.read(e.path)) there.push(e.path);
                const names = there.slice(0, 10).join("\n") + (there.length > 10 ? `\nand ${there.length - 10} more` : "");
                const replace = there.length > 0 && confirm(`Replace these project files? This cannot be undone.\n\n${names}\n\nCancel keeps them and imports only the rest.`);
                for (const e of files) {
                    if (!replace && there.includes(e.path)) continue;
                    const [ok, why] = await this.write(e.path, e.bytes, replace, false, 0n);
                    if (!ok) faults.push(`${e.path}: ${why}`);
                }
                if (faults.length) alert(`Not imported:\n\n${faults.slice(0, 10).join("\n")}${faults.length > 10 ? `\nand ${faults.length - 10} more` : ""}`);
            };
            input.click();
        } catch {}
    }
    async exportZip() {
        const [ok, text] = await this.list("");
        if (!ok) return;
        const { entries } = JSON.parse(text);
        const out = [];
        for (const e of entries) if (!e.folder) {
            const bytes = await this.read(e.path);
            if (bytes) out.push({ path: e.path, bytes });
        }
        const zip = zipWrite(out);
        const a = Object.assign(document.createElement("a"), { href: URL.createObjectURL(new Blob([zip], { type: "application/zip" })), download: "project.zip" });
        a.click();
        setTimeout(() => URL.revokeObjectURL(a.href), 1000);
    }
}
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

    async get(name) { return await this.do("readonly", s => s.get(name)); }
    async put(name, value) { return await this.do("readwrite", s => s.put(value, name)); }
    async del(name) { return await this.do("readwrite", s => s.delete(name)); }
    async allKeys() { return await this.do("readonly", s => s.getAllKeys()); }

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
        Object.assign(this, { events, live, canWatch: watch, waiting: 0, quit: false, again: false, limit: 0, own: new Set(), files: new Map(), saves: new Saves(), lines: new Map(), wanted: {},
            watched: new Map(), poll: 0, polling: false });
        // What browsers grant only on a click or a key is asked for again with the next.
        this.project = new Project(this);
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
                case ASK.LIST: this.projectAsk(first, "list", [text(w + 1)]); continue;
                case ASK.WRITE: {
                    const force = words[w + 1] !== 0, has = words[w + 2] !== 0;
                    const expected = BigInt(words[w + 3]) | (BigInt(words[w + 4]) << 32n);
                    const plen = words[w + 5], at2 = w + 6 + Math.ceil(plen / 4);
                    const path = text(w + 5);
                    const bytes = part(at2)[0];
                    this.projectAsk(first, "write", [path, bytes, force, has, expected]); continue;
                }
                case ASK.MOVE: {
                    const plen = words[w + 2], at2 = w + 3 + Math.ceil(plen / 4);
                    this.projectAsk(first, "move", [text(w + 2), text(at2), words[w + 1] !== 0]); continue;
                }
                case ASK.REMOVE: this.projectAsk(first, "remove", [text(w + 1)]); continue;
                case ASK.PICK_FOLDER: this.project.pickFolder().catch(e => console.warn(e)); continue;
                case ASK.IMPORT_ZIP: this.project.importZip(); continue;
                case ASK.EXPORT_ZIP: this.project.exportZip(); continue;
                case ASK.FOLDERS: this.projectAsk(first, "folders", [text(w + 1)]); continue;
                case ASK.OPEN_PROJECT: console.warn("a browser opens a project only through its own chooser"); continue;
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
        this.watched.set(request, { path, url: this.url(path), mark: undefined });
        if (!this.poll) this.poll = setInterval(() => this.look(), 250);
    }

    // Asks the server about each watched file with HEAD, which every static file server answers.
    // The first look is only the mark that later ones are compared with.
    async look() {
        if (this.polling) return;
        this.polling = true;
        try {
            await Promise.all([...this.watched].map(async ([request, it]) => {
                let mark;
                try {
                    mark = this.markOf(await fetch(it.url, { method: "HEAD", cache: "no-store" }));
                } catch { mark = "missing"; }
                if (it.mark === undefined) { it.mark = mark; return; }
                if (mark === it.mark) return;
                it.mark = mark;
                this.events.put(24, request);
            }));
        } finally {
            this.polling = false;
        }
    }

    projectAsk(request, op, args) {
        if (this.events.replaying) return;
        if (!this.live) {
            if (op === "list") {
                this.waiting++;
                (async () => {
                    try { await this.project.ready; const r = await this.project.list(...args); this.bring(request, resultBytes(r[0], r[1])); }
                    catch (e) { this.bring(request, resultBytes(false, "project list failed")); }
                    this.waiting--;
                })();
                return;
            }
            const text = "the browser preview cannot change project files";
            this.bring(request, resultBytes(false, text));
            return;
        }
        this.waiting++;
        (async () => {
            try {
                await this.project.ready;
                let r;
                if (op === "list") r = await this.project.list(...args);
                else if (op === "write") r = await this.project.write(...args);
                else if (op === "folders") r = [false, "the browser lets a page see only the folder that you pick"];
                else if (op === "move") r = await this.project.move(...args);
                else r = await this.project.remove(...args);
                this.bring(request, resultBytes(r[0], r[1]));
            } catch (e) {
                this.bring(request, resultBytes(false, `${op} failed: ${e?.message ?? e}`));
            }
            this.waiting--;
        })();
    }

    async read(request, path) {
        this.waiting++;
        try {
            let bytes = null;
            if (this.live) {
                try { bytes = await this.project.read(path); } catch {}
            }
            // What a picked folder lacks is not there, but for the interface fonts, which are the program's own.
            if (!bytes && !(this.live && this.project.dir && !path.startsWith("fonts/"))) {
                const answer = await fetch(this.url(path), { cache: this.watched.has(request) ? "no-store" : "default" });
                const it = this.watched.get(request);
                if (it && it.mark === undefined) it.mark = this.markOf(answer);
                if (answer.ok) bytes = new Uint8Array(await answer.arrayBuffer());
            }
            this.bring(request, bytes);
        } catch (e) {
            console.warn(`${path} did not come: ${e.message}`);
            const it = this.watched.get(request);
            if (it && it.mark === undefined) it.mark = "missing";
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
