// Plays `artery.gpu` streams with wgpu. `gpu/stream.blood` says what the words mean.
#include "window.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wgpu.h>

enum { VERSION = 1, NONE = 0xFFFFFFFFu, MAX_SLOTS = 16 };
enum {
    OP_VERSION = 1, OP_BUFFER, OP_WRITE_BUFFER, OP_TEXTURE, OP_WRITE_TEXTURE, OP_SAMPLER, OP_SHADER, OP_LAYOUT,
    OP_BIND_GROUP, OP_PIPELINE, OP_FREE,
    OP_BEGIN_PASS = 20, OP_SET_PIPELINE, OP_SET_BIND_GROUP, OP_SET_VERTICES, OP_SET_INDICES, OP_DRAW, OP_DRAW_INDEXED, OP_END_PASS,
};

typedef enum { EMPTY, BUFFER, TEXTURE, SAMPLER, SHADER, LAYOUT, BIND_GROUP, PIPELINE } Kind;
typedef struct {
    Kind kind;
    union {
        WGPUBuffer buffer;
        struct { WGPUTexture texture; WGPUTextureView view; };
        WGPUSampler sampler;
        WGPUShaderModule shader;
        WGPUBindGroupLayout layout;
        WGPUBindGroup group;
        WGPURenderPipeline pipeline;
    };
} Thing;

static WGPUInstance instance;
static WGPUAdapter adapter;
static WGPUDevice device;
static WGPUQueue queue;
static WGPUSurface surface;
static WGPUTextureFormat screen_format;
static uint32_t screen_width, screen_height;
// What stands in for the window when there is none, or none to be had this frame.
static WGPUTexture picture;
static bool windowed;
static Thing *things;
static uint32_t things_len;
static char error[2048];

static bool fail(const char *what) {
    // The first thing to go wrong is the one that matters.
    if (!error[0]) snprintf(error, sizeof error, "%s", what);
    return false;
}

static void on_error(WGPUDevice const *d, WGPUErrorType type, WGPUStringView message, void *a, void *b) {
    (void)d; (void)type; (void)a; (void)b;
    if (!error[0]) snprintf(error, sizeof error, "%.*s", (int)message.length, message.data);
}

static void on_adapter(WGPURequestAdapterStatus s, WGPUAdapter it, WGPUStringView message, void *a, void *b) {
    (void)a; (void)b;
    if (s == WGPURequestAdapterStatus_Success) adapter = it;
    else on_error(NULL, 0, message, NULL, NULL);
}

static void on_device(WGPURequestDeviceStatus s, WGPUDevice it, WGPUStringView message, void *a, void *b) {
    (void)a; (void)b;
    if (s == WGPURequestDeviceStatus_Success) device = it;
    else on_error(NULL, 0, message, NULL, NULL);
}

uint32_t artery_error(uint8_t *out, size_t n) {
    size_t len = strlen(error);
    if (len > n) len = n;
    memcpy(out, error, len);
    return (uint32_t)len;
}

static bool add_picture(void) {
    WGPUTextureDescriptor d = WGPU_TEXTURE_DESCRIPTOR_INIT;
    d.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
    d.size = (WGPUExtent3D){screen_width, screen_height, 1};
    d.format = screen_format;
    picture = wgpuDeviceCreateTexture(device, &d);
    return !error[0];
}

static bool size_screen(uint32_t width, uint32_t height) {
    screen_width = width;
    screen_height = height;
    if (picture) wgpuTextureRelease(picture);
    picture = NULL;
    if (!windowed) return add_picture();
    WGPUSurfaceConfiguration c = WGPU_SURFACE_CONFIGURATION_INIT;
    c.device = device;
    c.format = screen_format;
    c.usage = WGPUTextureUsage_RenderAttachment;
    c.width = width;
    c.height = height;
    c.presentMode = WGPUPresentMode_Fifo;
    wgpuSurfaceConfigure(surface, &c);
    return !error[0];
}

uint32_t artery_open(const uint8_t *title, size_t n, uint32_t width, uint32_t height, uint32_t with_window) {
    windowed = with_window != 0;
    if (windowed) {
        char name[256];
        const char *why = "";
        snprintf(name, sizeof name, "%.*s", (int)n, (const char *)title);
        if (!window_open(name, width, height, &why)) return fail(why);
    }
    instance = wgpuCreateInstance(NULL);
    if (!instance) return fail("wgpu would not start");
    if (windowed && !(surface = window_surface(instance))) return fail("the window has no surface to draw on");

    WGPURequestAdapterOptions a = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
    a.powerPreference = WGPUPowerPreference_HighPerformance;
    a.compatibleSurface = surface;
    WGPURequestAdapterCallbackInfo got_adapter = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
    got_adapter.mode = WGPUCallbackMode_AllowProcessEvents;
    got_adapter.callback = on_adapter;
    wgpuInstanceRequestAdapter(instance, &a, got_adapter);
    wgpuInstanceProcessEvents(instance);
    if (!adapter) return fail("no graphics adapter");

    WGPUDeviceDescriptor d = WGPU_DEVICE_DESCRIPTOR_INIT;
    d.uncapturedErrorCallbackInfo.callback = on_error;
    WGPURequestDeviceCallbackInfo got_device = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
    got_device.mode = WGPUCallbackMode_AllowProcessEvents;
    got_device.callback = on_device;
    wgpuAdapterRequestDevice(adapter, &d, got_device);
    wgpuInstanceProcessEvents(instance);
    if (!device) return fail("no graphics device");
    queue = wgpuDeviceGetQueue(device);

    screen_format = WGPUTextureFormat_RGBA8Unorm;
    if (windowed) {
        // Shaders encode colours for the screen themselves, so it must not be done again.
        WGPUSurfaceCapabilities can = WGPU_SURFACE_CAPABILITIES_INIT;
        wgpuSurfaceGetCapabilities(surface, adapter, &can);
        screen_format = WGPUTextureFormat_Undefined;
        for (size_t i = 0; i < can.formatCount && !screen_format; i++) {
            if (can.formats[i] == WGPUTextureFormat_BGRA8Unorm || can.formats[i] == WGPUTextureFormat_RGBA8Unorm)
                screen_format = can.formats[i];
        }
        wgpuSurfaceCapabilitiesFreeMembers(can);
        if (!screen_format) return fail("the window takes no plain 8-bit colours");
        return 1;
    }
    return size_screen(width, height);
}

uint32_t artery_poll(uint32_t *words, size_t n) {
    Input input;
    if (n != sizeof input / 4 || !window_poll(&input)) return 0;
    memcpy(words, &input, sizeof input);
    return 1;
}

static void let_go(Thing *t) {
    switch (t->kind) {
    case EMPTY: break;
    case BUFFER: wgpuBufferRelease(t->buffer); break;
    case TEXTURE: wgpuTextureViewRelease(t->view); wgpuTextureRelease(t->texture); break;
    case SAMPLER: wgpuSamplerRelease(t->sampler); break;
    case SHADER: wgpuShaderModuleRelease(t->shader); break;
    case LAYOUT: wgpuBindGroupLayoutRelease(t->layout); break;
    case BIND_GROUP: wgpuBindGroupRelease(t->group); break;
    case PIPELINE: wgpuRenderPipelineRelease(t->pipeline); break;
    }
    t->kind = EMPTY;
}

static Thing *make(uint32_t id, Kind kind) {
    if (id >= things_len) {
        uint32_t len = things_len ? things_len : 64;
        while (len <= id) len *= 2;
        things = realloc(things, len * sizeof *things);
        if (!things) abort();
        memset(things + things_len, 0, (len - things_len) * sizeof *things);
        things_len = len;
    }
    things[id].kind = kind;
    return &things[id];
}

// What an id names, or NULL with an error when it names nothing of that kind.
static Thing *find(uint32_t id, Kind kind) {
    if (id < things_len && things[id].kind == kind) return &things[id];
    snprintf(error, sizeof error, "the stream uses %u as a thing of kind %d, which it is not", id, kind);
    return NULL;
}

static float real(uint32_t word) {
    float f;
    memcpy(&f, &word, 4);
    return f;
}

static WGPUTextureFormat format(uint32_t word) {
    static const WGPUTextureFormat all[] = {
        0, WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_RGBA8UnormSrgb, WGPUTextureFormat_RGBA16Float, WGPUTextureFormat_Depth32Float};
    return word == 0 ? screen_format : word < 5 ? all[word] : WGPUTextureFormat_Undefined;
}

static void add_texture(const uint32_t *w) {
    WGPUTextureDescriptor d = WGPU_TEXTURE_DESCRIPTOR_INIT;
    d.usage = WGPUTextureUsage_TextureBinding | (w[8] ? WGPUTextureUsage_RenderAttachment : WGPUTextureUsage_CopyDst);
    d.format = format(w[1]);
    d.size = (WGPUExtent3D){w[2], w[3], w[4]};
    d.mipLevelCount = w[5];
    d.sampleCount = w[6];
    WGPUTextureViewDescriptor v = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
    v.dimension = w[7] ? WGPUTextureViewDimension_2DArray : WGPUTextureViewDimension_2D;
    Thing *t = make(w[0], TEXTURE);
    t->texture = wgpuDeviceCreateTexture(device, &d);
    t->view = wgpuTextureCreateView(t->texture, &v);
}

static void add_layout(const uint32_t *w, uint32_t n) {
    WGPUBindGroupLayoutEntry e[MAX_SLOTS];
    for (uint32_t i = 0; i < n; i++) {
        e[i] = (WGPUBindGroupLayoutEntry)WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
        e[i].binding = i;
        e[i].visibility = w[2 + i * 2];
        switch (w[1 + i * 2]) {
        case 0: e[i].buffer.type = WGPUBufferBindingType_Uniform; break;
        case 1: e[i].buffer.type = WGPUBufferBindingType_ReadOnlyStorage; break;
        case 2: case 3: e[i].texture.sampleType = WGPUTextureSampleType_Float; break;
        case 4: case 5: e[i].texture.sampleType = WGPUTextureSampleType_Depth; break;
        case 6: e[i].sampler.type = WGPUSamplerBindingType_Filtering; break;
        case 7: e[i].sampler.type = WGPUSamplerBindingType_Comparison; break;
        }
        if (w[1 + i * 2] == 3 || w[1 + i * 2] == 5) e[i].texture.viewDimension = WGPUTextureViewDimension_2DArray;
        else if (w[1 + i * 2] == 2 || w[1 + i * 2] == 4) e[i].texture.viewDimension = WGPUTextureViewDimension_2D;
    }
    WGPUBindGroupLayoutDescriptor d = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
    d.entryCount = n;
    d.entries = e;
    make(w[0], LAYOUT)->layout = wgpuDeviceCreateBindGroupLayout(device, &d);
}

static bool add_bind_group(const uint32_t *w, uint32_t n) {
    WGPUBindGroupEntry e[MAX_SLOTS];
    for (uint32_t i = 0; i < n; i++) {
        uint32_t id = w[2 + i];
        e[i] = (WGPUBindGroupEntry)WGPU_BIND_GROUP_ENTRY_INIT;
        e[i].binding = i;
        switch (id < things_len ? things[id].kind : EMPTY) {
        case BUFFER: e[i].buffer = things[id].buffer; e[i].size = WGPU_WHOLE_SIZE; break;
        case TEXTURE: e[i].textureView = things[id].view; break;
        case SAMPLER: e[i].sampler = things[id].sampler; break;
        default: return fail("a bind group holds something that cannot be bound");
        }
    }
    Thing *layout = find(w[1], LAYOUT);
    if (!layout) return false;
    WGPUBindGroupDescriptor d = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    d.layout = layout->layout;
    d.entryCount = n;
    d.entries = e;
    make(w[0], BIND_GROUP)->group = wgpuDeviceCreateBindGroup(device, &d);
    return true;
}

static bool add_pipeline(const uint32_t *w, const uint32_t *end) {
    static const WGPUCompareFunction compare[] = {
        WGPUCompareFunction_Always, WGPUCompareFunction_Less, WGPUCompareFunction_LessEqual, WGPUCompareFunction_Greater, WGPUCompareFunction_GreaterEqual};
    static const WGPUCullMode cull[] = {WGPUCullMode_None, WGPUCullMode_Back, WGPUCullMode_Front};
    static const WGPUVertexFormat kinds[] = {WGPUVertexFormat_Float32x2, WGPUVertexFormat_Float32x3, WGPUVertexFormat_Float32x4};

    Thing *shader = find(w[1], SHADER);
    WGPUBindGroupLayout layouts[4];
    uint32_t count = w[10];
    if (!shader || count > 4) return fail("a pipeline has too many layouts");
    for (uint32_t i = 0; i < count; i++) {
        Thing *l = find(w[11 + i], LAYOUT);
        if (!l) return false;
        layouts[i] = l->layout;
    }
    const uint32_t *v = w + 11 + count;
    uint32_t parts = *v++;
    if (parts > MAX_SLOTS || v + parts != end) return fail("a pipeline's words do not add up");

    WGPUVertexAttribute attributes[MAX_SLOTS];
    WGPUVertexBufferLayout vertex = WGPU_VERTEX_BUFFER_LAYOUT_INIT;
    vertex.stepMode = WGPUVertexStepMode_Vertex;
    vertex.arrayStride = 0;
    for (uint32_t i = 0; i < parts; i++) {
        attributes[i] = (WGPUVertexAttribute)WGPU_VERTEX_ATTRIBUTE_INIT;
        attributes[i].format = kinds[v[i]];
        attributes[i].offset = vertex.arrayStride;
        attributes[i].shaderLocation = i;
        vertex.arrayStride += 8 + 4 * v[i];
    }
    vertex.attributeCount = parts;
    vertex.attributes = attributes;

    WGPUPipelineLayoutDescriptor l = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
    l.bindGroupLayoutCount = count;
    l.bindGroupLayouts = layouts;
    WGPUPipelineLayout layout = wgpuDeviceCreatePipelineLayout(device, &l);

    WGPURenderPipelineDescriptor d = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
    d.layout = layout;
    d.vertex.module = shader->shader;
    d.vertex.entryPoint = (WGPUStringView){"vs", 2};
    d.vertex.bufferCount = parts ? 1 : 0;
    d.vertex.buffers = &vertex;
    d.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    d.primitive.cullMode = cull[w[2]];
    d.multisample.count = w[3];
    WGPUColorTargetState target = WGPU_COLOR_TARGET_STATE_INIT;
    WGPUFragmentState fragment = WGPU_FRAGMENT_STATE_INIT;
    if (w[4] != NONE) {
        target.format = format(w[4]);
        fragment.module = shader->shader;
        fragment.entryPoint = (WGPUStringView){"fs", 2};
        fragment.targetCount = 1;
        fragment.targets = &target;
        d.fragment = &fragment;
    }
    WGPUDepthStencilState depth = WGPU_DEPTH_STENCIL_STATE_INIT;
    if (w[5] != NONE) {
        depth.format = format(w[5]);
        depth.depthWriteEnabled = w[6] ? WGPUOptionalBool_True : WGPUOptionalBool_False;
        depth.depthCompare = compare[w[7]];
        depth.depthBias = (int32_t)w[8];
        depth.depthBiasSlopeScale = real(w[9]);
        d.depthStencil = &depth;
    }
    make(w[0], PIPELINE)->pipeline = wgpuDeviceCreateRenderPipeline(device, &d);
    wgpuPipelineLayoutRelease(layout);
    return true;
}

// What a pass draws into, held until its frame is handed over.
static WGPUTextureView held[64];
static uint32_t held_len;
static WGPUTexture shown;

// Takes the window's next picture. A window that was just resized or hidden may have none: then the
// frame goes to a picture nobody sees, so that what the stream makes is still made.
static WGPUTexture next_picture(void) {
    for (int attempt = 0; windowed && !shown && attempt < 2; attempt++) {
        WGPUSurfaceTexture s = WGPU_SURFACE_TEXTURE_INIT;
        wgpuSurfaceGetCurrentTexture(surface, &s);
        if (s.status == WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal || s.status == WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal) {
            shown = s.texture;
        } else {
            if (s.texture) wgpuTextureRelease(s.texture);
            if (!size_screen(screen_width, screen_height)) return NULL;
        }
    }
    if (shown) return shown;
    return picture || add_picture() ? picture : NULL;
}

static WGPUTextureView target_view(uint32_t id, uint32_t layer) {
    WGPUTextureViewDescriptor v = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
    v.dimension = WGPUTextureViewDimension_2D;
    v.baseArrayLayer = layer;
    v.arrayLayerCount = 1;
    Thing *t = id == 0 ? NULL : find(id, TEXTURE);
    WGPUTexture texture = id == 0 ? next_picture() : t ? t->texture : NULL;
    if (!texture || held_len == 64) return NULL;
    return held[held_len++] = wgpuTextureCreateView(texture, &v);
}

static WGPURenderPassEncoder begin_pass(WGPUCommandEncoder encoder, const uint32_t *w) {
    WGPURenderPassDescriptor d = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
    WGPURenderPassColorAttachment color = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
    WGPURenderPassDepthStencilAttachment depth = WGPU_RENDER_PASS_DEPTH_STENCIL_ATTACHMENT_INIT;
    if (w[0] != NONE) {
        if (!(color.view = target_view(w[0], 0))) return NULL;
        if (w[1] != NONE && !(color.resolveTarget = target_view(w[1], 0))) return NULL;
        color.loadOp = WGPULoadOp_Clear;
        // Once resolved, the samples have done their work.
        color.storeOp = w[1] != NONE ? WGPUStoreOp_Discard : WGPUStoreOp_Store;
        color.clearValue = (WGPUColor){real(w[2]), real(w[3]), real(w[4]), real(w[5])};
        d.colorAttachmentCount = 1;
        d.colorAttachments = &color;
    }
    if (w[6] != NONE) {
        if (!(depth.view = target_view(w[6], w[7]))) return NULL;
        depth.depthLoadOp = WGPULoadOp_Clear;
        depth.depthClearValue = real(w[8]);
        depth.depthStoreOp = w[9] ? WGPUStoreOp_Store : WGPUStoreOp_Discard;
        d.depthStencilAttachment = &depth;
    }
    return wgpuCommandEncoderBeginRenderPass(encoder, &d);
}

static bool step(uint32_t op, const uint32_t *w, uint32_t n, WGPUCommandEncoder encoder, WGPURenderPassEncoder *pass) {
    Thing *t;
    if (op > OP_BEGIN_PASS && !*pass) return fail("the stream draws outside a pass");
    switch (op) {
    case OP_VERSION: return w[0] == VERSION || fail("the stream is of another version than its player");
    case OP_BUFFER: {
        static const WGPUBufferUsage uses[] = {WGPUBufferUsage_Vertex, WGPUBufferUsage_Index, WGPUBufferUsage_Uniform, WGPUBufferUsage_Storage};
        WGPUBufferDescriptor d = WGPU_BUFFER_DESCRIPTOR_INIT;
        d.usage = uses[w[1]] | WGPUBufferUsage_CopyDst;
        d.size = w[2];
        make(w[0], BUFFER)->buffer = wgpuDeviceCreateBuffer(device, &d);
        return true;
    }
    case OP_WRITE_BUFFER:
        if (!(t = find(w[0], BUFFER))) return false;
        wgpuQueueWriteBuffer(queue, t->buffer, w[1], w + 2, (size_t)(n - 2) * 4);
        return true;
    case OP_TEXTURE: add_texture(w); return true;
    case OP_WRITE_TEXTURE: {
        if (!(t = find(w[0], TEXTURE))) return false;
        WGPUTexelCopyTextureInfo to = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
        to.texture = t->texture;
        to.mipLevel = w[1];
        to.origin.z = w[2];
        WGPUTexelCopyBufferLayout from = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
        from.bytesPerRow = w[5];
        from.rowsPerImage = w[4];
        WGPUExtent3D size = {w[3], w[4], 1};
        wgpuQueueWriteTexture(queue, &to, w + 6, (size_t)(n - 6) * 4, &from, &size);
        return true;
    }
    case OP_SAMPLER: {
        WGPUSamplerDescriptor d = WGPU_SAMPLER_DESCRIPTOR_INIT;
        d.addressModeU = d.addressModeV = w[1] ? WGPUAddressMode_Repeat : WGPUAddressMode_ClampToEdge;
        d.magFilter = d.minFilter = w[2] ? WGPUFilterMode_Linear : WGPUFilterMode_Nearest;
        d.mipmapFilter = w[2] ? WGPUMipmapFilterMode_Linear : WGPUMipmapFilterMode_Nearest;
        d.maxAnisotropy = (uint16_t)w[3];
        if (w[4]) d.compare = WGPUCompareFunction_LessEqual;
        make(w[0], SAMPLER)->sampler = wgpuDeviceCreateSampler(device, &d);
        return true;
    }
    case OP_SHADER: {
        if (w[1] > (size_t)(n - 2) * 4) return fail("a shader is longer than its words");
        WGPUShaderSourceWGSL text = WGPU_SHADER_SOURCE_WGSL_INIT;
        text.code = (WGPUStringView){(const char *)(w + 2), w[1]};
        WGPUShaderModuleDescriptor d = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
        d.nextInChain = &text.chain;
        make(w[0], SHADER)->shader = wgpuDeviceCreateShaderModule(device, &d);
        return true;
    }
    case OP_LAYOUT:
        if ((n - 1) / 2 > MAX_SLOTS) return fail("a layout has too many places");
        add_layout(w, (n - 1) / 2);
        return true;
    case OP_BIND_GROUP: return n - 2 <= MAX_SLOTS ? add_bind_group(w, n - 2) : fail("a bind group holds too much");
    case OP_PIPELINE: return add_pipeline(w, w + n);
    case OP_FREE:
        if (w[0] < things_len) let_go(&things[w[0]]);
        return true;
    case OP_BEGIN_PASS: return (*pass = begin_pass(encoder, w)) != NULL || fail("a pass has nothing to draw into");
    case OP_SET_PIPELINE:
        if (!(t = find(w[0], PIPELINE))) return false;
        wgpuRenderPassEncoderSetPipeline(*pass, t->pipeline);
        return true;
    case OP_SET_BIND_GROUP:
        if (!(t = find(w[1], BIND_GROUP))) return false;
        wgpuRenderPassEncoderSetBindGroup(*pass, w[0], t->group, 0, NULL);
        return true;
    case OP_SET_VERTICES:
        if (!(t = find(w[0], BUFFER))) return false;
        wgpuRenderPassEncoderSetVertexBuffer(*pass, 0, t->buffer, 0, WGPU_WHOLE_SIZE);
        return true;
    case OP_SET_INDICES:
        if (!(t = find(w[0], BUFFER))) return false;
        wgpuRenderPassEncoderSetIndexBuffer(*pass, t->buffer, WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE);
        return true;
    case OP_DRAW: wgpuRenderPassEncoderDraw(*pass, w[0], 1, 0, 0); return true;
    case OP_DRAW_INDEXED: wgpuRenderPassEncoderDrawIndexed(*pass, w[0], w[2], 0, 0, w[1]); return true;
    case OP_END_PASS:
        wgpuRenderPassEncoderEnd(*pass);
        wgpuRenderPassEncoderRelease(*pass);
        *pass = NULL;
        return true;
    }
    return fail("the stream has an operation its player does not know");
}

// Plays a stream whose picture is `width` by `height`, and shows it.
uint32_t artery_play(const uint32_t *words, size_t n, uint32_t width, uint32_t height) {
    if ((width != screen_width || height != screen_height) && !size_screen(width, height)) return 0;
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(device, NULL);
    WGPURenderPassEncoder pass = NULL;
    bool good = true;
    for (size_t at = 0; good && at < n;) {
        if (n - at < 2 || words[at + 1] > n - at - 2) {
            good = fail("the stream ends inside a command");
            break;
        }
        good = step(words[at], words + at + 2, words[at + 1], encoder, &pass);
        at += 2 + words[at + 1];
    }
    if (pass) wgpuRenderPassEncoderRelease(pass);
    if (good && !error[0]) {
        WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, NULL);
        wgpuQueueSubmit(queue, 1, &commands);
        wgpuCommandBufferRelease(commands);
    }
    wgpuCommandEncoderRelease(encoder);
    while (held_len) wgpuTextureViewRelease(held[--held_len]);
    if (shown) {
        if (good && !error[0]) wgpuSurfacePresent(surface);
        wgpuTextureRelease(shown);
        shown = NULL;
    }
    wgpuDevicePoll(device, false, NULL);
    return !error[0];
}

static void on_map(WGPUMapAsyncStatus s, WGPUStringView message, void *done, void *b) {
    (void)message; (void)b;
    *(bool *)done = s == WGPUMapAsyncStatus_Success;
}

// Copies the picture out as RGBA8, once there is no window.
uint32_t artery_read(uint8_t *out, size_t n) {
    uint32_t row = screen_width * 4, padded = (row + 255) & ~255u;
    if (windowed || n != (size_t)row * screen_height) return fail("only a picture without a window can be read, whole");
    WGPUBufferDescriptor d = WGPU_BUFFER_DESCRIPTOR_INIT;
    d.usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst;
    d.size = (uint64_t)padded * screen_height;
    WGPUBuffer buffer = wgpuDeviceCreateBuffer(device, &d);
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(device, NULL);
    WGPUTexelCopyTextureInfo from = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    from.texture = picture;
    WGPUTexelCopyBufferInfo to = WGPU_TEXEL_COPY_BUFFER_INFO_INIT;
    to.buffer = buffer;
    to.layout.bytesPerRow = padded;
    to.layout.rowsPerImage = screen_height;
    WGPUExtent3D size = {screen_width, screen_height, 1};
    wgpuCommandEncoderCopyTextureToBuffer(encoder, &from, &to, &size);
    WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, NULL);
    wgpuQueueSubmit(queue, 1, &commands);
    bool done = false;
    WGPUBufferMapCallbackInfo mapped = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
    mapped.mode = WGPUCallbackMode_AllowProcessEvents;
    mapped.callback = on_map;
    mapped.userdata1 = &done;
    wgpuBufferMapAsync(buffer, WGPUMapMode_Read, 0, d.size, mapped);
    wgpuDevicePoll(device, true, NULL);
    const uint8_t *texels = done ? wgpuBufferGetConstMappedRange(buffer, 0, d.size) : NULL;
    for (uint32_t y = 0; texels && y < screen_height; y++) memcpy(out + (size_t)y * row, texels + (size_t)y * padded, row);
    wgpuCommandBufferRelease(commands);
    wgpuCommandEncoderRelease(encoder);
    wgpuBufferRelease(buffer);
    return texels != NULL || fail("the picture could not be read");
}

void artery_close(void) {
    for (uint32_t i = 0; i < things_len; i++) let_go(&things[i]);
    free(things);
    if (picture) wgpuTextureRelease(picture);
    if (surface) wgpuSurfaceRelease(surface);
    if (queue) wgpuQueueRelease(queue);
    if (device) wgpuDeviceRelease(device);
    if (adapter) wgpuAdapterRelease(adapter);
    if (instance) wgpuInstanceRelease(instance);
    if (windowed) window_close();
}
