// Plays `artery.gpu` streams with the browser's WebGPU, and runs the module that writes them.
// `gpu/stream.blood` says what the words mean, `app/input.blood` what events hold, and
// `app/requests.blood` what a program asks for.
const VERSION = 2, NONE = 0xffffffff;
const FORMATS = [null, "r8unorm", "rg8unorm", "rgba8unorm", "rgba8unorm-srgb", "rgb10a2unorm", "r16float", "rg16float", "rgba16float", "r32float",
    "rg32float", "rgba32float", "r32uint", "rg11b10ufloat", "depth32float", "bc1-rgba-unorm-srgb", "bc3-rgba-unorm-srgb", "bc4-r-unorm",
    "bc5-rg-unorm", "bc7-rgba-unorm", "bc7-rgba-unorm-srgb", "bc6h-rgb-ufloat"];
const SHAPES = ["2d", "2d-array", "cube", "cube-array", "3d"];
const WRAPS = ["clamp-to-edge", "repeat", "mirror-repeat"];
const COMPARE = ["always", "less", "less-equal", "greater", "greater-equal", "equal"];
const CULL = ["none", "back", "front"];
const TOPOLOGY = ["triangle-list", "triangle-strip", "line-list"];
const PARTS = [["float32", 4], ["float32x2", 8], ["float32x3", 12], ["float32x4", 16], ["uint32", 4], ["uint32x2", 8], ["uint32x4", 16],
    ["unorm8x4", 4], ["uint8x4", 4], ["snorm8x4", 4], ["unorm16x2", 4], ["uint16x4", 8], ["float16x2", 4], ["float16x4", 8]];
const blend = (srcFactor, dstFactor) => ({ color: { srcFactor, dstFactor }, alpha: { srcFactor, dstFactor } });
const BLENDS = [undefined, blend("one", "one-minus-src-alpha"), blend("one", "one"), blend("dst", "zero")];
const texture = (sampleType, viewDimension = "2d", multisampled = false) => () => ({ texture: { sampleType, viewDimension, multisampled } });
const written = viewDimension => format => ({ storageTexture: { access: "write-only", format, viewDimension } });
const SLOTS = [
    () => ({ buffer: { type: "uniform" } }), () => ({ buffer: { type: "read-only-storage" } }), () => ({ buffer: { type: "storage" } }),
    () => ({ buffer: { type: "uniform", hasDynamicOffset: true } }),
    texture("float"), texture("float", "2d-array"), texture("float", "cube"), texture("float", "cube-array"), texture("float", "3d"),
    texture("unfilterable-float", "2d", true), texture("unfilterable-float"), texture("unfilterable-float", "2d-array"), texture("uint"),
    texture("depth"), texture("depth", "2d-array"), texture("depth", "cube"), texture("depth", "cube-array"), texture("depth", "2d", true),
    () => ({ sampler: { type: "filtering" } }), () => ({ sampler: { type: "non-filtering" } }), () => ({ sampler: { type: "comparison" } }),
    written("2d"), written("2d-array"), written("3d"),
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

    view(id, mip, layer) {
        const texture = id === 0 ? this.context.getCurrentTexture() : this.things[id].texture;
        return texture.createView({ dimension: "2d", baseMipLevel: mip, mipLevelCount: 1, baseArrayLayer: layer, arrayLayerCount: 1 });
    }

    // Plays the parts of one frame.
    play(making, drawing, freeing) {
        this.walk(making, (op, words, w, n) => this.make(op, words, w, n));
        this.encoder = this.device.createCommandEncoder();
        this.pass = this.compute = null;
        this.walk(drawing, (op, words, w, n) => this.draw(op, words, w, n));
        this.device.queue.submit([this.encoder.finish()]);
        this.walk(freeing, (op, words, w) => {
            const it = this.things[words[w]];
            (it?.buffer ?? it?.texture)?.destroy();
            this.things[words[w]] = undefined;
        });
    }

    walk(words, step) {
        this.bytes = new Uint8Array(words.buffer, words.byteOffset, words.byteLength);
        this.floats = new Float32Array(words.buffer, words.byteOffset, words.length);
        for (let at = 0; at < words.length; at += 2 + words[at + 1]) {
            if (at + 2 + words[at + 1] > words.length) throw new Error("the stream ends inside a command");
            step(words[at], words, at + 2, words[at + 1]);
        }
    }

    text(w, length) { return new TextDecoder().decode(this.bytes.subarray(w * 4, w * 4 + length)); }

    make(op, words, w, n) {
        const { device, things } = this, id = words[w], end = w + n;
        switch (op) {
        case 1:
            if (id !== VERSION) throw new Error("the stream is of another version than its player");
            break;
        case 2: {
            const U = GPUBufferUsage, uses = [U.VERTEX, U.INDEX, U.UNIFORM, U.STORAGE, U.INDIRECT];
            const usage = uses.reduce((all, use, i) => all | (words[w + 1] >> i & 1 ? use : 0), U.COPY_DST | U.COPY_SRC);
            things[id] = { buffer: device.createBuffer({ size: words[w + 2], usage }) };
            break;
        }
        case 3: device.queue.writeBuffer(things[id].buffer, words[w + 1], words, w + 2, n - 2); break;
        case 4: {
            const [, format, width, height, layers, mips, samples, shape, uses] = words.subarray(w, end);
            const U = GPUTextureUsage;
            const texture = device.createTexture({
                format: this.formatOf(format), size: [width, height, layers], mipLevelCount: mips, sampleCount: samples,
                dimension: shape === 4 ? "3d" : "2d",
                usage: U.TEXTURE_BINDING | U.COPY_SRC | (samples === 1 ? U.COPY_DST : 0) | (uses & 1 ? U.RENDER_ATTACHMENT : 0) | (uses & 2 ? U.STORAGE_BINDING : 0),
            });
            things[id] = { texture, view: texture.createView({ dimension: SHAPES[shape] }) };
            break;
        }
        case 5: {
            const [, mip, layer, width, height, row, rows] = words.subarray(w, w + 7);
            const { texture } = things[id], side = texture.format.startsWith("bc") ? 4 : 1;
            device.queue.writeTexture({ texture, mipLevel: mip, origin: [0, 0, layer] }, this.bytes.subarray((w + 7) * 4, end * 4),
                { bytesPerRow: row, rowsPerImage: rows }, [Math.ceil(width / side) * side, Math.ceil(height / side) * side]);
            break;
        }
        case 6: {
            const [, texture, shape, baseMipLevel, mipLevelCount, baseArrayLayer, arrayLayerCount] = words.subarray(w, end);
            things[id] = { view: things[texture].texture.createView({ dimension: SHAPES[shape], baseMipLevel, mipLevelCount, baseArrayLayer, arrayLayerCount }) };
            break;
        }
        case 7: {
            const wrap = WRAPS[words[w + 1]], filter = words[w + 2] ? "linear" : "nearest";
            things[id] = { sampler: device.createSampler({
                addressModeU: wrap, addressModeV: wrap, addressModeW: wrap, magFilter: filter, minFilter: filter, mipmapFilter: filter,
                maxAnisotropy: words[w + 3], compare: words[w + 4] === NONE ? undefined : COMPARE[words[w + 4]],
            }) };
            break;
        }
        case 8: things[id] = { shader: device.createShaderModule({ code: this.text(w + 2, words[w + 1]) }) }; break;
        case 9: {
            const entries = [];
            for (let i = 0; w + 1 + i * 3 < end; i++) {
                const [kind, visibility, format] = words.subarray(w + 1 + i * 3, w + 4 + i * 3);
                entries.push({ binding: i, visibility, ...SLOTS[kind](FORMATS[format]) });
            }
            things[id] = { layout: device.createBindGroupLayout({ entries }) };
            break;
        }
        case 10: {
            const entries = [];
            for (let i = 0; w + 2 + i * 3 < end; i++) {
                const [thing, offset, size] = words.subarray(w + 2 + i * 3, w + 5 + i * 3), it = things[thing];
                entries.push({ binding: i, resource: it.buffer ? { buffer: it.buffer, offset, size: size || undefined } : it.view ?? it.sampler });
            }
            things[id] = { group: device.createBindGroup({ layout: things[words[w + 1]].layout, entries }) };
            break;
        }
        case 11: things[id] = { pipeline: this.pipeline(words, w) }; break;
        case 12:
            things[id] = { pipeline: device.createComputePipeline({
                layout: this.pipelineLayout(words.subarray(w + 2, end)), compute: { module: things[words[w + 1]].shader, entryPoint: "cs" },
            }) };
            break;
        default: throw new Error(`the stream makes something its player does not know: ${op}`);
        }
    }

    pipelineLayout(ids) {
        return this.device.createPipelineLayout({ bindGroupLayouts: Array.from(ids, id => this.things[id].layout) });
    }

    pipeline(words, w) {
        const { floats } = this;
        const [, shader, cull, topology, samples, fragment, depth, depthWrite, compare] = words.subarray(w, w + 9);
        let v = w + 11;
        const targets = [], buffers = [];
        for (let i = words[v++]; i > 0; i--, v += 2) targets.push({ format: this.formatOf(words[v]), blend: BLENDS[words[v + 1]] });
        const layouts = words.subarray(v + 1, v + 1 + words[v]);
        v += 1 + layouts.length;
        let shaderLocation = 0;
        for (let i = words[v++]; i > 0; i--) {
            const buffer = { stepMode: words[v] ? "instance" : "vertex", arrayStride: 0, attributes: [] };
            const parts = words[v + 1];
            v += 2;
            for (let j = 0; j < parts; j++, v++, shaderLocation++) {
                const [format, size] = PARTS[words[v]];
                buffer.attributes.push({ format, offset: buffer.arrayStride, shaderLocation });
                buffer.arrayStride += size;
            }
            buffers.push(buffer);
        }
        const module = this.things[shader].shader;
        return this.device.createRenderPipeline({
            layout: this.pipelineLayout(layouts),
            vertex: { module, entryPoint: "vs", buffers },
            fragment: fragment ? { module, entryPoint: "fs", targets } : undefined,
            primitive: { topology: TOPOLOGY[topology], cullMode: CULL[cull] },
            multisample: { count: samples },
            depthStencil: depth === NONE ? undefined : {
                format: this.formatOf(depth), depthWriteEnabled: depthWrite !== 0, depthCompare: COMPARE[compare],
                depthBias: words[w + 9] | 0, depthBiasSlopeScale: floats[w + 10],
            },
        });
    }

    draw(op, words, w, n) {
        const { things, encoder, floats } = this, id = words[w], pass = this.pass ?? this.compute;
        switch (op) {
        case 14: encoder.copyBufferToBuffer(things[id].buffer, words[w + 1], things[words[w + 2]].buffer, words[w + 3], words[w + 4]); break;
        case 15:
            encoder.copyTextureToTexture({ texture: things[id].texture, origin: [0, 0, words[w + 1]] },
                { texture: things[words[w + 2]].texture, origin: [0, 0, words[w + 3]] }, [words[w + 4], words[w + 5]]);
            break;
        case 19: this.label = this.text(w + 1, id); break;
        case 20: {
            const spec = { label: this.label, colorAttachments: [] };
            if (id !== NONE) {
                spec.depthStencilAttachment = {
                    view: this.view(id, 0, words[w + 1]), depthLoadOp: words[w + 2] ? "load" : "clear", depthClearValue: floats[w + 3],
                    depthStoreOp: words[w + 4] ? "store" : "discard",
                };
            }
            for (let c = w + 6; c < w + n; c += 10) {
                spec.colorAttachments.push({
                    view: this.view(words[c], words[c + 1], words[c + 2]), resolveTarget: words[c + 3] === NONE ? undefined : this.view(words[c + 3], 0, 0),
                    loadOp: words[c + 4] ? "load" : "clear", clearValue: Array.from(floats.subarray(c + 5, c + 9)), storeOp: words[c + 9] ? "store" : "discard",
                });
            }
            this.pass = encoder.beginRenderPass(spec);
            break;
        }
        case 21: pass.setPipeline(things[id].pipeline); break;
        case 22: pass.setBindGroup(id, things[words[w + 1]].group, Array.from(words.subarray(w + 2, w + n))); break;
        case 23: pass.setVertexBuffer(id, things[words[w + 1]].buffer, words[w + 2]); break;
        case 24: pass.setIndexBuffer(things[id].buffer, "uint32", words[w + 1]); break;
        case 25: pass.draw(id, words[w + 2], 0, words[w + 1]); break;
        case 26: pass.drawIndexed(id, words[w + 1], words[w + 2], 0, words[w + 3]); break;
        case 27: pass.end(); this.pass = null; break;
        case 28: pass.drawIndirect(things[id].buffer, words[w + 1]); break;
        case 29: pass.drawIndexedIndirect(things[id].buffer, words[w + 1]); break;
        case 30: pass.setScissorRect(...words.subarray(w, w + 4)); break;
        case 31: pass.setViewport(...floats.subarray(w, w + 4), 0, 1); break;
        case 40: this.compute = encoder.beginComputePass({ label: this.label }); break;
        case 41: pass.dispatchWorkgroups(id, words[w + 1], words[w + 2]); break;
        case 42: pass.dispatchWorkgroupsIndirect(things[id].buffer, words[w + 1]); break;
        case 43: pass.end(); this.compute = null; break;
        default: throw new Error(`the stream draws something its player does not know: ${op}`);
        }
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
        adapter.requestDevice({ requiredFeatures: packed ? ["texture-compression-bc"] : [] }), WebAssembly.instantiateStreaming(fetch(url), {})]);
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
