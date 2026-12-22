// Plays `artery.gpu` streams with the browser's WebGPU, and runs the module that writes them.
// `gpu/stream.blood` says what the words mean.
const VERSION = 1, NONE = 0xffffffff, INPUT_WORDS = 17;
const FORMATS = [null, "rgba8unorm", "rgba8unorm-srgb", "rgba16float", "depth32float"];
const COMPARE = ["always", "less", "less-equal", "greater", "greater-equal"];
const CULL = ["none", "back", "front"];
const VERTEX = ["float32x2", "float32x3", "float32x4"];
const BUFFER_USES = [GPUBufferUsage.VERTEX, GPUBufferUsage.INDEX, GPUBufferUsage.UNIFORM, GPUBufferUsage.STORAGE];
const SLOTS = [
    { buffer: { type: "uniform" } }, { buffer: { type: "read-only-storage" } },
    { texture: { sampleType: "float" } }, { texture: { sampleType: "float", viewDimension: "2d-array" } },
    { texture: { sampleType: "depth" } }, { texture: { sampleType: "depth", viewDimension: "2d-array" } },
    { sampler: { type: "filtering" } }, { sampler: { type: "comparison" } },
];

class Player {
    constructor(device, context) {
        this.device = device;
        this.context = context;
        this.format = navigator.gpu.getPreferredCanvasFormat();
        this.things = [];
        context.configure({ device, format: this.format, alphaMode: "opaque" });
    }

    formatOf(word) { return word === 0 ? this.format : FORMATS[word]; }

    view(id, layer) {
        const texture = id === 0 ? this.context.getCurrentTexture() : this.things[id].texture;
        return texture.createView({ dimension: "2d", baseArrayLayer: layer, arrayLayerCount: 1 });
    }

    play(words) {
        const bytes = new Uint8Array(words.buffer, words.byteOffset, words.byteLength);
        const floats = new Float32Array(words.buffer, words.byteOffset, words.length);
        const { device, things } = this;
        const encoder = device.createCommandEncoder();
        const done = [];
        let pass = null;
        for (let at = 0; at < words.length; at += 2 + words[at + 1]) {
            const n = words[at + 1], w = at + 2, end = w + n;
            if (end > words.length) throw new Error("the stream ends inside a command");
            const id = words[w];
            switch (words[at]) {
            case 1:
                if (id !== VERSION) throw new Error("the stream is of another version than its player");
                break;
            case 2:
                things[id] = { buffer: device.createBuffer({ size: words[w + 2], usage: BUFFER_USES[words[w + 1]] | GPUBufferUsage.COPY_DST }) };
                break;
            case 3: device.queue.writeBuffer(things[id].buffer, words[w + 1], words, w + 2, n - 2); break;
            case 4: {
                const [, format, width, height, layers, mips, samples, shape, target] = words.subarray(w, end);
                const texture = device.createTexture({
                    format: this.formatOf(format), size: [width, height, layers], mipLevelCount: mips, sampleCount: samples,
                    usage: GPUTextureUsage.TEXTURE_BINDING | (target ? GPUTextureUsage.RENDER_ATTACHMENT : GPUTextureUsage.COPY_DST),
                });
                things[id] = { texture, view: texture.createView({ dimension: shape ? "2d-array" : "2d" }) };
                break;
            }
            case 5: {
                const [, mip, layer, width, height, row] = words.subarray(w, w + 6);
                device.queue.writeTexture({ texture: things[id].texture, mipLevel: mip, origin: [0, 0, layer] },
                    bytes.subarray((w + 6) * 4, end * 4), { bytesPerRow: row, rowsPerImage: height }, [width, height]);
                break;
            }
            case 6: {
                const wrap = words[w + 1] ? "repeat" : "clamp-to-edge", filter = words[w + 2] ? "linear" : "nearest";
                things[id] = { sampler: device.createSampler({
                    addressModeU: wrap, addressModeV: wrap, magFilter: filter, minFilter: filter, mipmapFilter: filter,
                    maxAnisotropy: words[w + 3], compare: words[w + 4] ? "less-equal" : undefined,
                }) };
                break;
            }
            case 7:
                things[id] = { shader: device.createShaderModule({
                    code: new TextDecoder().decode(bytes.subarray((w + 2) * 4, (w + 2) * 4 + words[w + 1])),
                }) };
                break;
            case 8: {
                const entries = [];
                for (let i = 0; w + 1 + i * 2 < end; i++) {
                    entries.push({ binding: i, visibility: words[w + 2 + i * 2], ...SLOTS[words[w + 1 + i * 2]] });
                }
                things[id] = { layout: device.createBindGroupLayout({ entries }) };
                break;
            }
            case 9: {
                const entries = [];
                for (let i = w + 2; i < end; i++) {
                    const it = things[words[i]];
                    entries.push({ binding: i - w - 2, resource: it.buffer ? { buffer: it.buffer } : it.view ?? it.sampler });
                }
                things[id] = { group: device.createBindGroup({ layout: things[words[w + 1]].layout, entries }) };
                break;
            }
            case 10: things[id] = { pipeline: this.pipeline(words, floats, w) }; break;
            case 11:
                // The commands of this frame may still use it.
                done.push(things[id]);
                things[id] = undefined;
                break;
            case 20: {
                const color = words[w], resolve = words[w + 1], depth = words[w + 6];
                const spec = { colorAttachments: [] };
                if (color !== NONE) {
                    spec.colorAttachments.push({
                        view: this.view(color, 0), resolveTarget: resolve !== NONE ? this.view(resolve, 0) : undefined,
                        loadOp: "clear", storeOp: resolve !== NONE ? "discard" : "store", clearValue: Array.from(floats.subarray(w + 2, w + 6)),
                    });
                }
                if (depth !== NONE) {
                    spec.depthStencilAttachment = {
                        view: this.view(depth, words[w + 7]), depthLoadOp: "clear", depthClearValue: floats[w + 8],
                        depthStoreOp: words[w + 9] ? "store" : "discard",
                    };
                }
                pass = encoder.beginRenderPass(spec);
                break;
            }
            case 21: pass.setPipeline(things[id].pipeline); break;
            case 22: pass.setBindGroup(id, things[words[w + 1]].group); break;
            case 23: pass.setVertexBuffer(0, things[id].buffer); break;
            case 24: pass.setIndexBuffer(things[id].buffer, "uint32"); break;
            case 25: pass.draw(id); break;
            case 26: pass.drawIndexed(id, words[w + 2], 0, 0, words[w + 1]); break;
            case 27: pass.end(); break;
            default: throw new Error(`the stream has an operation its player does not know: ${words[at]}`);
            }
        }
        device.queue.submit([encoder.finish()]);
        for (const it of done) (it.buffer ?? it.texture)?.destroy();
    }

    pipeline(words, floats, w) {
        const [, shader, cull, samples, color, depth, depthWrite, compare] = words.subarray(w, w + 8);
        const layouts = Array.from(words.subarray(w + 11, w + 11 + words[w + 10]), id => this.things[id].layout);
        const parts = w + 11 + layouts.length;
        const attributes = [];
        let stride = 0;
        for (let i = 0; i < words[parts]; i++) {
            const kind = words[parts + 1 + i];
            attributes.push({ format: VERTEX[kind], offset: stride, shaderLocation: i });
            stride += 8 + 4 * kind;
        }
        const module = this.things[shader].shader;
        return this.device.createRenderPipeline({
            layout: this.device.createPipelineLayout({ bindGroupLayouts: layouts }),
            vertex: { module, entryPoint: "vs", buffers: stride ? [{ arrayStride: stride, attributes }] : [] },
            fragment: color === NONE ? undefined : { module, entryPoint: "fs", targets: [{ format: this.formatOf(color) }] },
            primitive: { topology: "triangle-list", cullMode: CULL[cull] },
            multisample: { count: samples },
            depthStencil: depth === NONE ? undefined : {
                format: this.formatOf(depth), depthWriteEnabled: depthWrite !== 0, depthCompare: COMPARE[compare],
                depthBias: words[w + 8] | 0, depthBiasSlopeScale: floats[w + 9],
            },
        });
    }
}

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

// The words of `artery.app.Input`, kept up to date from the page's events.
class Input {
    constructor(canvas) {
        this.words = new Uint32Array(INPUT_WORDS);
        this.floats = new Float32Array(this.words.buffer);
        const point = e => {
            const dense = canvas.width / canvas.clientWidth;
            this.floats[3] = e.offsetX * dense;
            this.floats[4] = e.offsetY * dense;
            // Browsers count left, right and middle; the engine counts left, middle and right.
            this.words[8] = (e.buttons & 1) | (e.buttons & 4) >> 1 | (e.buttons & 2) << 1;
        };
        canvas.addEventListener("pointermove", e => {
            const dense = canvas.width / canvas.clientWidth;
            point(e);
            this.floats[5] += e.movementX * dense;
            this.floats[6] += e.movementY * dense;
        });
        canvas.addEventListener("pointerdown", e => { canvas.setPointerCapture(e.pointerId); point(e); });
        canvas.addEventListener("pointerup", point);
        canvas.addEventListener("pointercancel", () => { this.words[8] = 0; });
        canvas.addEventListener("contextmenu", e => e.preventDefault());
        canvas.addEventListener("wheel", e => {
            e.preventDefault();
            this.floats[7] -= e.deltaMode === 0 ? e.deltaY / 100 : e.deltaY / 3;
        }, { passive: false });
        const key = down => e => {
            const usage = KEYS.get(e.code);
            if (usage === undefined) return;
            const bit = 1 << (usage % 32), word = 9 + (usage >> 5);
            this.words[word] = down ? this.words[word] | bit : this.words[word] & ~bit;
            // Keep the page still, but leave the browser its own shortcuts.
            if (!e.ctrlKey && !e.metaKey && !e.altKey && !/^F\d/.test(e.code)) e.preventDefault();
        };
        addEventListener("keydown", key(true));
        addEventListener("keyup", key(false));
        addEventListener("blur", () => this.words.fill(0, 8));
    }

    // Movement counts from one frame to the next.
    settle() { this.floats.fill(0, 5, 8); }
}

// A program's module, with room to pass it words.
class Program {
    constructor(exports) {
        this.e = exports;
        exports.__wasm_call_ctors?.();
        this.small = exports.blood_alloc(INPUT_WORDS * 4 + 8, 16) >>> 0;
        this.first = 1;
        this.call(exports.artery_start(this.small));
        this.handle = this.number();
    }

    number() { return new BigUint64Array(this.e.memory.buffer, this.small, 1)[0]; }

    call(good) {
        if (good) return;
        const say = this.e.blood_last_trap_msg?.() >>> 0;
        let text = "";
        if (say) for (const b = new Uint8Array(this.e.memory.buffer), at = { i: say }; b[at.i]; at.i++) text += String.fromCharCode(b[at.i]);
        throw new Error(`the program stopped: ${text || "no reason given"}`);
    }

    // The words of the next frame, good until the one after.
    frame(input) {
        new Uint32Array(this.e.memory.buffer, this.small + 8, INPUT_WORDS).set(input);
        this.call(this.e.artery_frame(this.handle, this.small + 8, INPUT_WORDS, this.first));
        this.first = 0;
        this.call(this.e.artery_length(this.handle, this.small));
        const length = Number(this.number());
        if (!(length <= this.room)) {
            if (this.words) this.e.blood_free(this.words, this.room * 4);
            this.room = Math.ceil(length * 1.5);
            this.words = this.e.blood_alloc(this.room * 4, 16) >>> 0;
            if (!this.words) throw new Error("out of memory");
        }
        this.call(this.e.artery_words(this.handle, this.words, length));
        return new Uint32Array(this.e.memory.buffer, this.words, length);
    }
}

// Runs the module at `url` on `canvas`, and calls `shown` after the first picture. With `shot` it
// plays that many seconds, 60 steps each, and stops.
export async function run(url, canvas, { shown = () => {}, shot = null } = {}) {
    if (!navigator.gpu) throw new Error("This browser has no WebGPU. Try a current Chrome, Edge, Safari or Firefox.");
    const adapter = await navigator.gpu.requestAdapter({ powerPreference: "high-performance" });
    if (!adapter) throw new Error("This browser found no graphics card it can use.");
    const [device, module] = await Promise.all([adapter.requestDevice(), WebAssembly.instantiateStreaming(fetch(url), {})]);
    let broken = null;
    device.addEventListener("uncapturederror", e => { broken ??= e.error.message; });
    device.lost.then(e => { broken ??= `the graphics card was lost: ${e.message}`; });

    const player = new Player(device, canvas.getContext("webgpu"));
    const program = new Program(module.instance.exports);
    const input = new Input(canvas);
    const step = seconds => {
        const dense = devicePixelRatio, most = device.limits.maxTextureDimension2D;
        const width = Math.max(1, Math.min(most, Math.round(canvas.clientWidth * dense)));
        const height = Math.max(1, Math.min(most, Math.round(canvas.clientHeight * dense)));
        if (canvas.width !== width) canvas.width = width;
        if (canvas.height !== height) canvas.height = height;
        input.words[0] = width;
        input.words[1] = height;
        input.floats[2] = seconds;
        player.play(program.frame(input.words));
        input.settle();
        if (broken) throw new Error(broken);
    };
    if (shot !== null) {
        for (let i = 0; i <= shot * 60; i++) step(i === 0 ? 0 : 1 / 60);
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
