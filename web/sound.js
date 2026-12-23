// Sound: a ring on the browser's own sound thread, which the frames keep filled.

export const SOUND_RATE = 48000;

// Runs on the sound thread. When the ring runs dry the last sample dies away and what follows
// rises, so a stall is a pause and never a click, as in `desktop/sound.c`.
const RING = `registerProcessor("artery-ring", class extends AudioWorkletProcessor {
    constructor() {
        super();
        Object.assign(this, { parts: [], at: 0, have: 0, enough: 2400, dry: true, resting: false, rise: 0, last: [0, 0], played: 0, gaps: 0, turn: 0 });
        this.port.onmessage = ({ data }) => {
            this.resting = !data.samples;
            if (!data.samples) return;
            this.parts.push(data.samples);
            this.have += data.samples.length / 2;
            this.enough = data.enough;
        };
    }
    process(_, [out]) {
        if (this.dry && this.have >= this.enough) this.dry = false;
        for (let i = 0; i < out[0].length; i++) {
            if (!this.dry && this.have === 0) {
                this.dry = true;
                this.rise = 0;
                if (!this.resting) this.gaps++;
            }
            let part = this.dry ? null : this.parts[0];
            for (let side = 0; side < 2; side++) {
                const now = part ? part[this.at * 2 + side] : 0;
                if (this.dry) this.last[side] *= 0.98;
                else if (this.rise >= 1) this.last[side] = now;
                else this.last[side] = this.last[side] * 0.98 + (now * this.rise - this.last[side] * 0.98) * this.rise;
                out[side][i] = this.last[side];
            }
            if (!part) continue;
            this.rise = Math.min(1, this.rise + 1 / 240);
            this.have--;
            this.played++;
            if (++this.at * 2 === part.length) {
                this.parts.shift();
                this.at = 0;
            }
        }
        if (this.turn++ % 4 === 0) this.port.postMessage([this.played, this.gaps, this.dry]);
        return true;
    }
});`;

export class Speakers {
    constructor(program) {
        Object.assign(this, { program, late: 0, gaps: 0, sent: 0, played: 0, told: 0, dry: true, gap: 0.02, last: 0 });
        // Browsers hold sound back until the player has touched the page.
        this.wake = () => { if (this.context?.state === "suspended") this.context.resume(); };
        for (const e of ["pointerup", "keydown", "touchend"]) addEventListener(e, this.wake);
        this.rest = () => { if (document.hidden) this.node?.port.postMessage({}); };
        document.addEventListener("visibilitychange", this.rest);
        this.open().catch(e => console.warn(`There is no sound: ${e.message}`));
    }

    async open() {
        const context = new AudioContext({ sampleRate: SOUND_RATE, latencyHint: "interactive" });
        this.context = context;
        const url = URL.createObjectURL(new Blob([RING], { type: "text/javascript" }));
        try { await context.audioWorklet.addModule(url); } finally { URL.revokeObjectURL(url); }
        const node = new AudioWorkletNode(context, "artery-ring", { numberOfInputs: 0, outputChannelCount: [2] });
        node.port.onmessage = ({ data }) => {
            [this.played, this.gaps, this.dry] = data;
            this.told = performance.now();
        };
        node.connect(context.destination);
        this.node = node;
    }

    // Makes the sound that is missing: as much as the longest wait of late, and a bit.
    fill() {
        const now = performance.now(), past = this.last ? (now - this.last) / 1000 : 0;
        this.last = now;
        this.gap = Math.max(this.gap * Math.exp(-past * 0.1), Math.min(past, 0.2));
        if (this.context?.state !== "running" || !this.node || !this.told) {
            this.late = 0;
            return;
        }
        const since = this.dry ? 0 : Math.min(Math.round((now - this.told) * SOUND_RATE / 1000), 4800);
        const have = Math.max(0, this.sent - this.played - since), enough = Math.floor(this.gap * 1.25 * SOUND_RATE) + 768;
        this.late = have / SOUND_RATE + (this.context.outputLatency || this.context.baseLatency);
        const missing = enough - have;
        if (missing < 128) return;
        const samples = this.program.sound(missing);
        this.sent += missing;
        this.node.port.postMessage({ samples, enough: Math.floor(enough * 0.9) }, [samples.buffer]);
    }

    close() {
        for (const e of ["pointerup", "keydown", "touchend"]) removeEventListener(e, this.wake);
        document.removeEventListener("visibilitychange", this.rest);
        this.node?.port.postMessage({});
        // The end fades first.
        setTimeout(() => this.context?.close(), 100);
    }
}
