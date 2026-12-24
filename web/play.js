// Plays `artery.gpu` streams with the browser's WebGPU. `gpu/stream.blood` says what the words mean.
const VERSION = 5, NONE = 0xffffffff;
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

export class Player {
    constructor(device, context) {
        this.device = device;
        this.context = context;
        this.format = navigator.gpu.getPreferredCanvasFormat();
        this.things = [];
        // Events for the program: what it asked to read, and how long passes took.
        this.told = [];
        this.readings = [];
        this.canTime = device.features.has("timestamp-query");
        this.checks = [];
        // How many shader and pipeline checks are still waiting for the GPU to answer.
        this.checking = 0;
        context.configure({ device, format: this.format, alphaMode: "opaque" });
    }

    formatOf(word) { return word === 0 ? this.format : FORMATS[word]; }

    view(id, mip, layer) {
        const texture = id === 0 ? this.context.getCurrentTexture() : this.things[id].texture;
        return texture.createView({ dimension: "2d", baseMipLevel: mip, mipLevelCount: 1, baseArrayLayer: layer, arrayLayerCount: 1 });
    }

    // Plays the parts of one frame.
    play(making, drawing, freeing) {
        this.timed = null;
        this.walk(making, (op, words, w, n) => this.make(op, words, w, n));
        this.encoder = this.device.createCommandEncoder();
        this.pass = this.compute = null;
        this.walk(drawing, (op, words, w, n) => this.draw(op, words, w, n));
        this.finishTiming();
        this.device.queue.submit([this.encoder.finish()]);
        this.fetchReadings();
        this.walk(freeing, (op, words, w) => {
            const it = this.things[words[w]];
            (it?.buffer ?? it?.texture)?.destroy();
            this.things[words[w]] = undefined;
        });
    }

    // A buffer to bring words back in. `done` gets them once they are there.
    reading(size, done) {
        const at = this.readings.findIndex(r => !r.busy && r.buffer.size >= size);
        const r = at >= 0 ? this.readings[at] : { buffer: this.device.createBuffer({ size, usage: GPUBufferUsage.MAP_READ | GPUBufferUsage.COPY_DST }) };
        if (at < 0) this.readings.push(r);
        Object.assign(r, { size, done, busy: true, fresh: true });
        return r.buffer;
    }

    fetchReadings() {
        for (const r of this.readings) {
            if (!r.fresh) continue;
            r.fresh = false;
            r.buffer.mapAsync(GPUMapMode.READ, 0, r.size).then(() => {
                r.done(r.buffer.getMappedRange(0, r.size).slice(0));
                r.buffer.unmap();
                r.busy = false;
            }, () => {});
        }
    }

    startTiming() {
        if (!this.canTime) return;
        this.times ??= this.device.createQuerySet({ type: "timestamp", count: 256 });
        this.ticks ??= this.device.createBuffer({ size: 256 * 8, usage: GPUBufferUsage.QUERY_RESOLVE | GPUBufferUsage.COPY_SRC });
        this.timed = [];
    }

    // Where the pass that begins writes its times.
    timePass() {
        if (!this.timed || this.timed.length === 128) return undefined;
        const i = this.timed.push(this.label) - 1;
        return { querySet: this.times, beginningOfPassWriteIndex: i * 2, endOfPassWriteIndex: i * 2 + 1 };
    }

    finishTiming() {
        const labels = this.timed;
        if (!labels?.length) return;
        const size = labels.length * 16, into = this.reading(size, buffer => {
            const ticks = new BigUint64Array(buffer), words = [];
            labels.forEach((label, i) => {
                const bytes = new TextEncoder().encode(label), padded = new Uint8Array(Math.ceil(bytes.length / 4) * 4);
                padded.set(bytes);
                const seconds = Math.max(0, Number(ticks[i * 2 + 1] - ticks[i * 2]) * 1e-9);
                words.push(...new Uint32Array(new Float32Array([seconds]).buffer), bytes.length, ...new Uint32Array(padded.buffer));
            });
            this.told.push([23, words.length, ...words]);
        });
        this.encoder.resolveQuerySet(this.times, 0, labels.length * 2, this.ticks, 0);
        this.encoder.copyBufferToBuffer(this.ticks, 0, into, 0, size);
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
        case 46: {
            const [, mip, layer, x, y, width, height, row, rows] = words.subarray(w, w + 9);
            const { texture } = things[id], side = texture.format.startsWith("bc") ? 4 : 1;
            device.queue.writeTexture({ texture, mipLevel: mip, origin: [x, y, layer] }, this.bytes.subarray((w + 9) * 4, end * 4),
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
        case 8: {
            const shader = device.createShaderModule({ code: this.text(w + 2, words[w + 1]) });
            things[id] = { shader };
            const check = this.checks[this.checks.length - 1];
            if (check) {
                check.shaders++;
                shader.getCompilationInfo().then(info => {
                    for (const m of info.messages) {
                        if (m.type !== "error") continue;
                        const line = m.lineNum >= check.userLine ? m.lineNum - check.userLine + 1 : 1;
                        const said = `line ${line}:${m.linePos}: ${m.message}`;
                        if (!check.compile.includes(said)) check.compile.push(said);
                    }
                    check.shaders--;
                    this.finishCheck(check);
                }, e => {
                    check.why.push(String(e?.message ?? e));
                    check.shaders--;
                    this.finishCheck(check);
                });
            }
            break;
        }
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
        case 17: this.startTiming(); break;
        case 44: {
            const check = { request: words[w], userLine: words[w + 1], shaders: 0, scope: false, reported: false, compile: [], why: [] };
            this.checks.push(check);
            this.checking++;
            device.pushErrorScope("validation");
            break;
        }
        case 45: {
            const check = this.checks.pop();
            if (!check || check.request !== words[w]) throw new Error("a check ends that did not begin");
            device.popErrorScope().then(error => {
                if (error) check.why.push(error.message);
                check.scope = true;
                this.finishCheck(check);
            }, e => {
                check.why.push(String(e?.message ?? e));
                check.scope = true;
                this.finishCheck(check);
            });
            break;
        }
        default: throw new Error(`the stream makes something its player does not know: ${op}`);
        }
    }

    // Tells the program how a check went once both its shaders and its pipelines have answered.
    finishCheck(check) {
        if (!check.scope || check.shaders > 0 || check.reported) return;
        check.reported = true;
        this.checking--;
        const sourceLine = n => +n >= check.userLine ? +n - check.userLine + 1 : 1;
        const translated = check.why.map(t => t
            .replace(/wgsl:(\d+):(\d+)/g, (_, l, c) => `wgsl:${sourceLine(l)}:${c}`)
            .replace(/\bline (\d+)\b/gi, (_, l) => `line ${sourceLine(l)}`)).join("\n");
        const text = check.compile.length ? check.compile.join("\n") : translated;
        const bytes = new TextEncoder().encode(text);
        const payload = new Uint32Array(3 + Math.ceil(bytes.length / 4));
        payload[0] = check.request;
        payload[1] = bytes.length ? 0 : 1;
        payload[2] = bytes.length;
        new Uint8Array(payload.buffer, 12).set(bytes);
        this.told.push([25, payload.length, ...payload]);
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
        case 16: {
            const request = id, size = words[w + 3];
            encoder.copyBufferToBuffer(things[words[w + 1]].buffer, words[w + 2], this.reading(size, buffer => {
                this.told.push([22, 1 + size / 4, request, ...new Uint32Array(buffer)]);
            }), 0, size);
            break;
        }
        case 19: this.label = this.text(w + 1, id); break;
        case 20: {
            const spec = { label: this.label, colorAttachments: [], timestampWrites: this.timePass() };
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
        case 40: this.compute = encoder.beginComputePass({ label: this.label, timestampWrites: this.timePass() }); break;
        case 41: pass.dispatchWorkgroups(id, words[w + 1], words[w + 2]); break;
        case 42: pass.dispatchWorkgroupsIndirect(things[id].buffer, words[w + 1]); break;
        case 43: pass.end(); this.compute = null; break;
        default: throw new Error(`the stream draws something its player does not know: ${op}`);
        }
    }
}
