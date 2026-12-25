// Plays `artery.gpu` streams with wgpu. `gpu/stream.blood` says what the words mean.
#define _GNU_SOURCE
#include "window.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wgpu.h>

enum { VERSION = 5, NONE = 0xFFFFFFFFu, MAX_SLOTS = 24, MAX_COLORS = 8, MAX_BUFFERS = 8, MAX_PARTS = 16 };
enum {
    OP_VERSION = 1, OP_BUFFER, OP_WRITE_BUFFER, OP_TEXTURE, OP_WRITE_TEXTURE, OP_VIEW, OP_SAMPLER, OP_SHADER, OP_LAYOUT,
    OP_BIND_GROUP, OP_PIPELINE, OP_COMPUTE_PIPELINE, OP_FREE, OP_COPY_BUFFER, OP_COPY_TEXTURE, OP_READ_BUFFER, OP_TIME,
    OP_LABEL = 19, OP_BEGIN_PASS, OP_SET_PIPELINE, OP_SET_BIND_GROUP, OP_SET_VERTICES, OP_SET_INDICES, OP_DRAW, OP_DRAW_INDEXED,
    OP_END_PASS, OP_DRAW_INDIRECT, OP_DRAW_INDEXED_INDIRECT, OP_SCISSOR, OP_VIEWPORT,
    OP_BEGIN_COMPUTE = 40, OP_DISPATCH, OP_DISPATCH_INDIRECT, OP_END_COMPUTE,
    OP_CHECK_BEGIN = 44, OP_CHECK_END, OP_WRITE_TEXTURE_REGION = 46,
};

typedef enum { EMPTY, BUFFER, TEXTURE, SAMPLER, SHADER, LAYOUT, BIND_GROUP, PIPELINE, COMPUTE_PIPELINE } Kind;
typedef struct {
    Kind kind;
    union {
        WGPUBuffer buffer;
        // A view of part of a texture has no texture of its own.
        struct { WGPUTexture texture; WGPUTextureView view; };
        WGPUSampler sampler;
        WGPUShaderModule shader;
        WGPUBindGroupLayout layout;
        WGPUBindGroup group;
        WGPURenderPipeline pipeline;
        WGPUComputePipeline compute;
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
static bool windowed, packed_textures, can_time;
static WGPUPresentMode present_mode = WGPUPresentMode_Fifo, unsynced_mode = WGPUPresentMode_Fifo;
static Thing *things;
static uint32_t things_len;
static char error[2048];

// Events for the program: what it asked to read, and how long passes took.
static uint32_t *told;
static size_t told_len, told_room;

static uint32_t *tell(uint32_t kind, uint32_t words) {
    if (told_len + words + 2 > told_room) {
        told_room = (told_len + words + 2) * 2;
        told = realloc(told, told_room * sizeof *told);
        if (!told) abort();
    }
    uint32_t *w = told + told_len;
    told_len += words + 2;
    w[0] = kind;
    w[1] = words;
    return w + 2;
}

// Hands over the events since the last call, and answers how many words they are. With too little
// room it hands over none, to be asked again with more.
uint32_t artery_told(uint32_t *out, size_t n) {
    size_t len = told_len;
    if (len <= n) {
        memcpy(out, told, len * sizeof *told);
        told_len = 0;
    }
    return (uint32_t)len;
}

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
    c.presentMode = present_mode;
    wgpuSurfaceConfigure(surface, &c);
    return !error[0];
}

uint32_t artery_open(uint32_t width, uint32_t height, uint32_t with_window) {
    windowed = with_window != 0;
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

    WGPUFeatureName features[2];
    size_t features_len = 0;
    if ((packed_textures = wgpuAdapterHasFeature(adapter, WGPUFeatureName_TextureCompressionBC))) features[features_len++] = WGPUFeatureName_TextureCompressionBC;
    if ((can_time = wgpuAdapterHasFeature(adapter, WGPUFeatureName_TimestampQuery))) features[features_len++] = WGPUFeatureName_TimestampQuery;
    WGPUDeviceDescriptor d = WGPU_DEVICE_DESCRIPTOR_INIT;
    d.requiredFeatures = features;
    d.requiredFeatureCount = features_len;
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
        // The newest picture that is whole, or else the newest at once, torn or not.
        for (size_t i = 0; i < can.presentModeCount; i++) {
            if (can.presentModes[i] == WGPUPresentMode_Mailbox) unsynced_mode = WGPUPresentMode_Mailbox;
            if (can.presentModes[i] == WGPUPresentMode_Immediate && unsynced_mode == WGPUPresentMode_Fifo) unsynced_mode = WGPUPresentMode_Immediate;
        }
        wgpuSurfaceCapabilitiesFreeMembers(can);
        if (!screen_format) return fail("the window takes no plain 8-bit colours");
        return 1;
    }
    return size_screen(width, height);
}

// The bits of `artery.app.Host`.
uint32_t artery_features(void) { return packed_textures ? 1 : 0; }

static void let_go(Thing *t) {
    switch (t->kind) {
    case EMPTY: break;
    case BUFFER: wgpuBufferRelease(t->buffer); break;
    case TEXTURE: 
        wgpuTextureViewRelease(t->view);
        if (t->texture) wgpuTextureRelease(t->texture);
        break;
    case SAMPLER: wgpuSamplerRelease(t->sampler); break;
    case SHADER: wgpuShaderModuleRelease(t->shader); break;
    case LAYOUT: wgpuBindGroupLayoutRelease(t->layout); break;
    case BIND_GROUP: wgpuBindGroupRelease(t->group); break;
    case PIPELINE: wgpuRenderPipelineRelease(t->pipeline); break;
    case COMPUTE_PIPELINE: wgpuComputePipelineRelease(t->compute); break;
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
        0, WGPUTextureFormat_R8Unorm, WGPUTextureFormat_RG8Unorm, WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_RGBA8UnormSrgb,
        WGPUTextureFormat_RGB10A2Unorm, WGPUTextureFormat_R16Float, WGPUTextureFormat_RG16Float, WGPUTextureFormat_RGBA16Float,
        WGPUTextureFormat_R32Float, WGPUTextureFormat_RG32Float, WGPUTextureFormat_RGBA32Float, WGPUTextureFormat_R32Uint,
        WGPUTextureFormat_RG11B10Ufloat, WGPUTextureFormat_Depth32Float, WGPUTextureFormat_BC1RGBAUnormSrgb,
        WGPUTextureFormat_BC3RGBAUnormSrgb, WGPUTextureFormat_BC4RUnorm, WGPUTextureFormat_BC5RGUnorm, WGPUTextureFormat_BC7RGBAUnorm,
        WGPUTextureFormat_BC7RGBAUnormSrgb, WGPUTextureFormat_BC6HRGBUfloat};
    return word == 0 ? screen_format : word < sizeof all / sizeof *all ? all[word] : WGPUTextureFormat_Undefined;
}

static WGPUTextureViewDimension shape(uint32_t word) {
    static const WGPUTextureViewDimension all[] = {
        WGPUTextureViewDimension_2D, WGPUTextureViewDimension_2DArray, WGPUTextureViewDimension_Cube, WGPUTextureViewDimension_CubeArray,
        WGPUTextureViewDimension_3D};
    return word < 5 ? all[word] : WGPUTextureViewDimension_Undefined;
}

static void add_texture(const uint32_t *w) {
    WGPUTextureDescriptor d = WGPU_TEXTURE_DESCRIPTOR_INIT;
    // Whole textures can be copied from, and all but multisampled ones into.
    d.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopySrc | (w[6] == 1 ? WGPUTextureUsage_CopyDst : 0) |
              (w[8] & 1 ? WGPUTextureUsage_RenderAttachment : 0) | (w[8] & 2 ? WGPUTextureUsage_StorageBinding : 0);
    d.dimension = w[7] == 4 ? WGPUTextureDimension_3D : WGPUTextureDimension_2D;
    d.format = format(w[1]);
    d.size = (WGPUExtent3D){w[2], w[3], w[4]};
    d.mipLevelCount = w[5];
    d.sampleCount = w[6];
    WGPUTextureViewDescriptor v = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
    v.dimension = shape(w[7]);
    Thing *t = make(w[0], TEXTURE);
    t->texture = wgpuDeviceCreateTexture(device, &d);
    t->view = wgpuTextureCreateView(t->texture, &v);
}

static void add_layout(const uint32_t *w, uint32_t n) {
    static const WGPUTextureSampleType samples[] = {
        WGPUTextureSampleType_Float, WGPUTextureSampleType_Float, WGPUTextureSampleType_Float, WGPUTextureSampleType_Float,
        WGPUTextureSampleType_Float, WGPUTextureSampleType_UnfilterableFloat, WGPUTextureSampleType_UnfilterableFloat,
        WGPUTextureSampleType_UnfilterableFloat, WGPUTextureSampleType_Uint, WGPUTextureSampleType_Depth, WGPUTextureSampleType_Depth,
        WGPUTextureSampleType_Depth, WGPUTextureSampleType_Depth, WGPUTextureSampleType_Depth};
    static const uint32_t shapes[] = {0, 1, 2, 3, 4, 0, 0, 1, 0, 0, 1, 2, 3, 0};
    WGPUBindGroupLayoutEntry e[MAX_SLOTS];
    for (uint32_t i = 0; i < n; i++) {
        uint32_t kind = w[1 + i * 3];
        e[i] = (WGPUBindGroupLayoutEntry)WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
        e[i].binding = i;
        e[i].visibility = w[2 + i * 3];
        if (kind == 0 || kind == 3) {
            e[i].buffer.type = WGPUBufferBindingType_Uniform;
            e[i].buffer.hasDynamicOffset = kind == 3;
        } else if (kind == 1) e[i].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
        else if (kind == 2) e[i].buffer.type = WGPUBufferBindingType_Storage;
        else if (kind < 18) {
            e[i].texture.sampleType = samples[kind - 4];
            e[i].texture.viewDimension = shape(shapes[kind - 4]);
            e[i].texture.multisampled = kind == 9 || kind == 17;
        } else if (kind < 21) {
            e[i].sampler.type = kind == 18 ? WGPUSamplerBindingType_Filtering : kind == 19 ? WGPUSamplerBindingType_NonFiltering : WGPUSamplerBindingType_Comparison;
        } else {
            e[i].storageTexture.access = WGPUStorageTextureAccess_WriteOnly;
            e[i].storageTexture.format = format(w[3 + i * 3]);
            e[i].storageTexture.viewDimension = shape(kind == 21 ? 0 : kind == 22 ? 1 : 4);
        }
    }
    WGPUBindGroupLayoutDescriptor d = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
    d.entryCount = n;
    d.entries = e;
    make(w[0], LAYOUT)->layout = wgpuDeviceCreateBindGroupLayout(device, &d);
}

static bool add_bind_group(const uint32_t *w, uint32_t n) {
    WGPUBindGroupEntry e[MAX_SLOTS];
    for (uint32_t i = 0; i < n; i++) {
        uint32_t id = w[2 + i * 3];
        e[i] = (WGPUBindGroupEntry)WGPU_BIND_GROUP_ENTRY_INIT;
        e[i].binding = i;
        switch (id < things_len ? things[id].kind : EMPTY) {
        case BUFFER:
            e[i].buffer = things[id].buffer;
            e[i].offset = w[3 + i * 3];
            e[i].size = w[4 + i * 3] ? w[4 + i * 3] : WGPU_WHOLE_SIZE;
            break;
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

static const WGPUCompareFunction compare[] = {
    WGPUCompareFunction_Always, WGPUCompareFunction_Less, WGPUCompareFunction_LessEqual, WGPUCompareFunction_Greater,
    WGPUCompareFunction_GreaterEqual, WGPUCompareFunction_Equal};

static WGPUPipelineLayout pipeline_layout(const uint32_t *ids, uint32_t count) {
    WGPUBindGroupLayout layouts[4];
    if (count > 4) return fail("a pipeline has too many layouts"), NULL;
    for (uint32_t i = 0; i < count; i++) {
        Thing *l = find(ids[i], LAYOUT);
        if (!l) return NULL;
        layouts[i] = l->layout;
    }
    WGPUPipelineLayoutDescriptor l = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
    l.bindGroupLayoutCount = count;
    l.bindGroupLayouts = layouts;
    return wgpuDeviceCreatePipelineLayout(device, &l);
}

static bool add_pipeline(const uint32_t *w, const uint32_t *end) {
    static const WGPUCullMode cull[] = {WGPUCullMode_None, WGPUCullMode_Back, WGPUCullMode_Front};
    static const WGPUPrimitiveTopology topology[] = {
        WGPUPrimitiveTopology_TriangleList, WGPUPrimitiveTopology_TriangleStrip, WGPUPrimitiveTopology_LineList};
    static const struct { WGPUVertexFormat format; uint32_t bytes; } kinds[] = {
        {WGPUVertexFormat_Float32, 4}, {WGPUVertexFormat_Float32x2, 8}, {WGPUVertexFormat_Float32x3, 12}, {WGPUVertexFormat_Float32x4, 16},
        {WGPUVertexFormat_Uint32, 4}, {WGPUVertexFormat_Uint32x2, 8}, {WGPUVertexFormat_Uint32x4, 16}, {WGPUVertexFormat_Unorm8x4, 4},
        {WGPUVertexFormat_Uint8x4, 4}, {WGPUVertexFormat_Snorm8x4, 4}, {WGPUVertexFormat_Unorm16x2, 4}, {WGPUVertexFormat_Uint16x4, 8},
        {WGPUVertexFormat_Float16x2, 4}, {WGPUVertexFormat_Float16x4, 8}};
    static const WGPUBlendState blends[] = {
        {{WGPUBlendOperation_Add, WGPUBlendFactor_One, WGPUBlendFactor_Zero}, {WGPUBlendOperation_Add, WGPUBlendFactor_One, WGPUBlendFactor_Zero}},
        {{WGPUBlendOperation_Add, WGPUBlendFactor_One, WGPUBlendFactor_OneMinusSrcAlpha}, {WGPUBlendOperation_Add, WGPUBlendFactor_One, WGPUBlendFactor_OneMinusSrcAlpha}},
        {{WGPUBlendOperation_Add, WGPUBlendFactor_One, WGPUBlendFactor_One}, {WGPUBlendOperation_Add, WGPUBlendFactor_One, WGPUBlendFactor_One}},
        {{WGPUBlendOperation_Add, WGPUBlendFactor_Dst, WGPUBlendFactor_Zero}, {WGPUBlendOperation_Add, WGPUBlendFactor_Dst, WGPUBlendFactor_Zero}}};

    Thing *shader = find(w[1], SHADER);
    if (!shader) return false;
    WGPURenderPipelineDescriptor d = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
    d.vertex.module = shader->shader;
    d.vertex.entryPoint = (WGPUStringView){"vs", 2};
    d.primitive.cullMode = cull[w[2]];
    d.primitive.topology = topology[w[3]];
    d.multisample.count = w[4];

    WGPUDepthStencilState depth = WGPU_DEPTH_STENCIL_STATE_INIT;
    if (w[6] != NONE) {
        depth.format = format(w[6]);
        depth.depthWriteEnabled = w[7] ? WGPUOptionalBool_True : WGPUOptionalBool_False;
        depth.depthCompare = compare[w[8]];
        depth.depthBias = (int32_t)w[9];
        depth.depthBiasSlopeScale = real(w[10]);
        d.depthStencil = &depth;
    }

    const uint32_t *v = w + 11;
    WGPUColorTargetState targets[MAX_COLORS];
    WGPUFragmentState fragment = WGPU_FRAGMENT_STATE_INIT;
    uint32_t colors = *v++;
    if (colors > MAX_COLORS) return fail("a pipeline has too many colours");
    for (uint32_t i = 0; i < colors; i++, v += 2) {
        targets[i] = (WGPUColorTargetState)WGPU_COLOR_TARGET_STATE_INIT;
        targets[i].format = format(v[0]);
        if (v[1]) targets[i].blend = &blends[v[1]];
    }
    if (w[5]) {
        fragment.module = shader->shader;
        fragment.entryPoint = (WGPUStringView){"fs", 2};
        fragment.targetCount = colors;
        fragment.targets = targets;
        d.fragment = &fragment;
    }

    uint32_t count = *v++;
    const uint32_t *layouts = v;
    v += count;

    WGPUVertexAttribute attributes[MAX_PARTS];
    WGPUVertexBufferLayout buffers[MAX_BUFFERS];
    uint32_t buffer_count = *v++, location = 0;
    if (buffer_count > MAX_BUFFERS) return fail("a pipeline has too many vertex buffers");
    for (uint32_t i = 0; i < buffer_count; i++) {
        buffers[i] = (WGPUVertexBufferLayout)WGPU_VERTEX_BUFFER_LAYOUT_INIT;
        buffers[i].stepMode = *v++ ? WGPUVertexStepMode_Instance : WGPUVertexStepMode_Vertex;
        buffers[i].arrayStride = 0;
        buffers[i].attributes = attributes + location;
        uint32_t parts = *v++;
        if (location + parts > MAX_PARTS) return fail("a vertex has too many parts");
        buffers[i].attributeCount = parts;
        for (uint32_t j = 0; j < parts; j++, v++, location++) {
            attributes[location] = (WGPUVertexAttribute)WGPU_VERTEX_ATTRIBUTE_INIT;
            attributes[location].format = kinds[*v].format;
            attributes[location].offset = buffers[i].arrayStride;
            attributes[location].shaderLocation = location;
            buffers[i].arrayStride += kinds[*v].bytes;
        }
    }
    if (v != end) return fail("a pipeline's words do not add up");
    d.vertex.bufferCount = buffer_count;
    d.vertex.buffers = buffers;

    d.layout = pipeline_layout(layouts, count);
    if (!d.layout) return false;
    make(w[0], PIPELINE)->pipeline = wgpuDeviceCreateRenderPipeline(device, &d);
    wgpuPipelineLayoutRelease(d.layout);
    return true;
}

static bool add_compute_pipeline(const uint32_t *w, uint32_t n) {
    Thing *shader = find(w[1], SHADER);
    if (!shader) return false;
    WGPUComputePipelineDescriptor d = WGPU_COMPUTE_PIPELINE_DESCRIPTOR_INIT;
    d.compute.module = shader->shader;
    d.compute.entryPoint = (WGPUStringView){"cs", 2};
    d.layout = pipeline_layout(w + 2, n - 2);
    if (!d.layout) return false;
    make(w[0], COMPUTE_PIPELINE)->compute = wgpuDeviceCreateComputePipeline(device, &d);
    wgpuPipelineLayoutRelease(d.layout);
    return true;
}

// What a pass draws into, held until its frame is handed over.
static WGPUTextureView held[256];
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

static WGPUTextureView target_view(uint32_t id, uint32_t mip, uint32_t layer) {
    WGPUTextureViewDescriptor v = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
    v.dimension = WGPUTextureViewDimension_2D;
    v.baseMipLevel = mip;
    v.mipLevelCount = 1;
    v.baseArrayLayer = layer;
    v.arrayLayerCount = 1;
    Thing *t = id == 0 ? NULL : find(id, TEXTURE);
    WGPUTexture texture = id == 0 ? next_picture() : t ? t->texture : NULL;
    if (!texture || held_len == 256) return NULL;
    return held[held_len++] = wgpuTextureCreateView(texture, &v);
}

// What the drawing part is in the middle of.
static struct {
    WGPUCommandEncoder encoder;
    WGPURenderPassEncoder pass;
    WGPUComputePassEncoder compute;
    WGPUStringView label;
} now;

// Something on its way back from the GPU. Finished ones are used again for what is no longer than they are.
typedef struct Reading {
    struct Reading *next;
    WGPUBuffer buffer;
    uint32_t size, bytes, request;
    // The labels of the timed passes, one after another, each ended by a 0, or NULL for words a program asked for.
    char *labels;
    // Taken, and already asked for.
    bool busy, asked;
} Reading;

static Reading *readings;

static Reading *reading(uint32_t bytes) {
    Reading *r = readings;
    while (r && (r->busy || r->size < bytes)) r = r->next;
    if (!r) {
        r = calloc(1, sizeof *r);
        if (!r) abort();
        WGPUBufferDescriptor d = WGPU_BUFFER_DESCRIPTOR_INIT;
        d.usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst;
        d.size = r->size = bytes;
        r->buffer = wgpuDeviceCreateBuffer(device, &d);
        r->next = readings;
        readings = r;
    }
    r->bytes = bytes;
    r->busy = true;
    return r;
}

static void on_read(WGPUMapAsyncStatus s, WGPUStringView message, void *it, void *b) {
    (void)message; (void)b;
    Reading *r = it;
    const void *data = s == WGPUMapAsyncStatus_Success ? wgpuBufferGetConstMappedRange(r->buffer, 0, r->bytes) : NULL;
    if (data && !r->labels) {
        uint32_t *w = tell(22, 1 + r->bytes / 4);
        w[0] = r->request;
        memcpy(w + 1, data, r->bytes);
    } else if (data) {
        const uint64_t *ticks = data;
        float period = wgpuQueueGetTimestampPeriod(queue);
        uint32_t words = 0, passes = r->bytes / 16;
        const char *label = r->labels;
        for (uint32_t i = 0; i < passes; i++, label += strlen(label) + 1) words += 2 + ((uint32_t)strlen(label) + 3) / 4;
        uint32_t *w = tell(23, words);
        memset(w, 0, words * 4);
        label = r->labels;
        for (uint32_t i = 0; i < passes; i++, label += strlen(label) + 1) {
            float seconds = ticks[i * 2 + 1] > ticks[i * 2] ? (float)(ticks[i * 2 + 1] - ticks[i * 2]) * period * 1e-9f : 0;
            memcpy(w, &seconds, 4);
            w[1] = (uint32_t)strlen(label);
            memcpy(w + 2, label, w[1]);
            w += 2 + (w[1] + 3) / 4;
        }
    }
    if (data) wgpuBufferUnmap(r->buffer);
    free(r->labels);
    r->labels = NULL;
    r->busy = r->asked = false;
}

// Has what this frame copied into readings brought back.
static void fetch_readings(void) {
    for (Reading *r = readings; r; r = r->next) {
        if (!r->busy || r->asked) continue;
        r->asked = true;
        WGPUBufferMapCallbackInfo mapped = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
        mapped.mode = WGPUCallbackMode_AllowProcessEvents;
        mapped.callback = on_read;
        mapped.userdata1 = r;
        wgpuBufferMapAsync(r->buffer, WGPUMapMode_Read, 0, r->bytes, mapped);
    }
}

// The passes of a frame that is timed, two times each.
enum { MOST_TIMED = 128 };
static struct {
    bool on;
    WGPUQuerySet times;
    WGPUBuffer ticks;
    uint32_t passes;
    char *labels;
    size_t labels_len;
} timing;

static void start_timing(void) {
    if (!can_time) return;
    if (!timing.times) {
        WGPUQuerySetDescriptor q = WGPU_QUERY_SET_DESCRIPTOR_INIT;
        q.type = WGPUQueryType_Timestamp;
        q.count = MOST_TIMED * 2;
        timing.times = wgpuDeviceCreateQuerySet(device, &q);
        WGPUBufferDescriptor d = WGPU_BUFFER_DESCRIPTOR_INIT;
        d.usage = WGPUBufferUsage_QueryResolve | WGPUBufferUsage_CopySrc;
        d.size = MOST_TIMED * 16;
        timing.ticks = wgpuDeviceCreateBuffer(device, &d);
    }
    timing.on = true;
    timing.passes = 0;
    timing.labels_len = 0;
    timing.labels = NULL;
}

// Where the pass that begins writes its times, or NULL when nobody asked.
static const WGPUPassTimestampWrites *time_pass(void) {
    static WGPUPassTimestampWrites writes;
    if (!timing.on || timing.passes == MOST_TIMED) return NULL;
    timing.labels = realloc(timing.labels, timing.labels_len + now.label.length + 1);
    if (!timing.labels) abort();
    memcpy(timing.labels + timing.labels_len, now.label.data, now.label.length);
    timing.labels_len += now.label.length + 1;
    timing.labels[timing.labels_len - 1] = 0;
    writes = (WGPUPassTimestampWrites)WGPU_PASS_TIMESTAMP_WRITES_INIT;
    writes.querySet = timing.times;
    writes.beginningOfPassWriteIndex = timing.passes * 2;
    writes.endOfPassWriteIndex = timing.passes++ * 2 + 1;
    return &writes;
}

static void finish_timing(void) {
    if (timing.on && timing.passes) {
        Reading *r = reading(timing.passes * 16);
        r->labels = timing.labels;
        wgpuCommandEncoderResolveQuerySet(now.encoder, timing.times, 0, timing.passes * 2, timing.ticks, 0);
        wgpuCommandEncoderCopyBufferToBuffer(now.encoder, timing.ticks, 0, r->buffer, 0, r->bytes);
    }
    timing.on = false;
}

static bool begin_pass(const uint32_t *w) {
    WGPURenderPassDescriptor d = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
    WGPURenderPassColorAttachment colors[MAX_COLORS];
    WGPURenderPassDepthStencilAttachment depth = WGPU_RENDER_PASS_DEPTH_STENCIL_ATTACHMENT_INIT;
    d.label = now.label;
    if (w[0] != NONE) {
        if (!(depth.view = target_view(w[0], 0, w[1]))) return false;
        depth.depthLoadOp = w[2] ? WGPULoadOp_Load : WGPULoadOp_Clear;
        depth.depthClearValue = real(w[3]);
        depth.depthStoreOp = w[4] ? WGPUStoreOp_Store : WGPUStoreOp_Discard;
        d.depthStencilAttachment = &depth;
    }
    if (w[5] > MAX_COLORS) return false;
    for (uint32_t i = 0; i < w[5]; i++) {
        const uint32_t *c = w + 6 + i * 10;
        colors[i] = (WGPURenderPassColorAttachment)WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
        if (!(colors[i].view = target_view(c[0], c[1], c[2]))) return false;
        if (c[3] != NONE && !(colors[i].resolveTarget = target_view(c[3], 0, 0))) return false;
        colors[i].loadOp = c[4] ? WGPULoadOp_Load : WGPULoadOp_Clear;
        colors[i].clearValue = (WGPUColor){real(c[5]), real(c[6]), real(c[7]), real(c[8])};
        colors[i].storeOp = c[9] ? WGPUStoreOp_Store : WGPUStoreOp_Discard;
    }
    d.colorAttachmentCount = w[5];
    d.colorAttachments = colors;
    d.timestampWrites = time_pass();
    return (now.pass = wgpuCommandEncoderBeginRenderPass(now.encoder, &d)) != NULL;
}

// Checks of shaders and pipelines. Their messages come back as they are ready, and a failure is
// reported to the program instead of ending it.
typedef struct Check {
    struct Check *next;
    uint32_t request;
    uint32_t user_line;
    bool scope_done;
    char *why;
    size_t why_len, why_room;
} Check;

static Check *checks, *open_check;

static void check_add(Check *c, const char *text, size_t len) {
    if (!len) return;
    if (c->why_len + len + 1 > c->why_room) {
        c->why_room = (c->why_len + len + 1) * 2;
        c->why = realloc(c->why, c->why_room);
        if (!c->why) abort();
    }
    memcpy(c->why + c->why_len, text, len);
    c->why_len += len;
    c->why[c->why_len] = 0;
}

static void check_newline(Check *c) {
    if (c->why_len && c->why[c->why_len - 1] != '\n') check_add(c, "\n", 1);
}

static void check_finished(Check *c) {
    if (!c->scope_done) return;
    Check **at = &checks;
    while (*at && *at != c) at = &(*at)->next;
    if (*at) *at = c->next;
    uint32_t bytes = (uint32_t)c->why_len;
    uint32_t n = 3 + (bytes + 3) / 4;
    uint32_t *w = tell(25, n);
    w[0] = c->request;
    w[1] = bytes == 0 ? 1 : 0;
    w[2] = bytes;
    memset(w + 3, 0, (n - 3) * 4);
    if (bytes) memcpy(w + 3, c->why, bytes);
    free(c->why);
    free(c);
}

static void check_report(Check *c, const char *text, size_t len) {
    char *copy = malloc(len + 1);
    if (!copy) abort();
    memcpy(copy, text, len);
    copy[len] = 0;
    char *current = NULL, *save = NULL;
    size_t cur_len = 0;
    bool located = false;
    for (char *line = strtok_r(copy, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        while (*line == ' ' || *line == '\t' || *line == '\r') line++;
        size_t n = strlen(line);
        while (n && (line[n - 1] == ' ' || line[n - 1] == '\t' || line[n - 1] == '\r')) line[--n] = 0;
        if (!n) continue;
        if (strstr(line, "Validation Error") || strstr(line, "Caused by:") || strstr(line, "In wgpu")) continue;
        char *loc = strstr(line, "wgsl:");
        if (loc) {
            unsigned ln = 0, col = 0;
            if (sscanf(loc, "wgsl:%u:%u", &ln, &col) < 1) { ln = 0; col = 0; }
            if (ln) {
                located = true;
                if (cur_len) {
                    uint32_t src = ln;
                    if (c->user_line > 1) src = ln >= c->user_line ? ln - c->user_line + 1 : 1;
                    char head[64];
                    int hn = snprintf(head, sizeof head, "line %u:%u: ", src, col);
                    check_newline(c);
                    if (hn > 0) check_add(c, head, (size_t)hn);
                    check_add(c, current, cur_len);
                    cur_len = 0;
                }
            }
            continue;
        }
        if ((unsigned char)line[0] >= 0x80) continue;
        if (strstr(line, "\xe2\x94\x82")) continue;
        size_t add = strlen(line);
        char *grown = realloc(current, cur_len + (cur_len ? 1 : 0) + add + 1);
        if (!grown) abort();
        current = grown;
        if (cur_len) current[cur_len++] = ' ';
        memcpy(current + cur_len, line, add);
        cur_len += add;
        current[cur_len] = 0;
    }
    if (cur_len && !located) { check_newline(c); check_add(c, current, cur_len); }
    free(current);
    free(copy);
}

static void on_scope(WGPUPopErrorScopeStatus status, WGPUErrorType type, WGPUStringView message, void *userdata1, void *userdata2) {
    (void)userdata2;
    Check *c = userdata1;
    if ((status == WGPUPopErrorScopeStatus_Success && type != WGPUErrorType_NoError) || status != WGPUPopErrorScopeStatus_Success) {
        if (message.data && message.length) check_report(c, message.data, message.length);
        // A failure is never told as a success, even when nothing of its message was understood.
        if (!c->why_len && message.data) check_add(c, message.data, message.length);
        if (!c->why_len) check_add(c, "refused without a reason", 24);
    }
    c->scope_done = true;
    check_finished(c);
}

// Makes and writes things.
static bool make_step(uint32_t op, const uint32_t *w, uint32_t n) {
    Thing *t;
    switch (op) {
    case OP_VERSION: return w[0] == VERSION || fail("the stream is of another version than its player");
    case OP_BUFFER: {
        WGPUBufferDescriptor d = WGPU_BUFFER_DESCRIPTOR_INIT;
        d.usage = (w[1] & 1 ? WGPUBufferUsage_Vertex : 0) | (w[1] & 2 ? WGPUBufferUsage_Index : 0) | (w[1] & 4 ? WGPUBufferUsage_Uniform : 0) |
                  (w[1] & 8 ? WGPUBufferUsage_Storage : 0) | (w[1] & 16 ? WGPUBufferUsage_Indirect : 0) | WGPUBufferUsage_CopyDst | WGPUBufferUsage_CopySrc;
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
        if (!(t = find(w[0], TEXTURE)) || !t->texture) return fail("a view is written to");
        WGPUTexelCopyTextureInfo to = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
        to.texture = t->texture;
        to.mipLevel = w[1];
        to.origin.z = w[2];
        WGPUTexelCopyBufferLayout from = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
        from.bytesPerRow = w[5];
        from.rowsPerImage = w[6];
        // Levels of packed textures are whole blocks, however small they are.
        WGPUTextureFormat f = wgpuTextureGetFormat(t->texture);
        uint32_t side = f >= WGPUTextureFormat_BC1RGBAUnorm && f <= WGPUTextureFormat_BC7RGBAUnormSrgb ? 4 : 1;
        WGPUExtent3D size = {(w[3] + side - 1) / side * side, (w[4] + side - 1) / side * side, 1};
        wgpuQueueWriteTexture(queue, &to, w + 7, (size_t)(n - 7) * 4, &from, &size);
        return true;
    }
    case OP_WRITE_TEXTURE_REGION: {
        if (!(t = find(w[0], TEXTURE)) || !t->texture) return fail("a view is written to");
        WGPUTexelCopyTextureInfo to = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
        to.texture = t->texture;
        to.mipLevel = w[1];
        to.origin.x = w[3];
        to.origin.y = w[4];
        to.origin.z = w[2];
        WGPUTexelCopyBufferLayout from = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
        from.bytesPerRow = w[7];
        from.rowsPerImage = w[8];
        WGPUTextureFormat f = wgpuTextureGetFormat(t->texture);
        uint32_t side = f >= WGPUTextureFormat_BC1RGBAUnorm && f <= WGPUTextureFormat_BC7RGBAUnormSrgb ? 4 : 1;
        WGPUExtent3D size = {(w[5] + side - 1) / side * side, (w[6] + side - 1) / side * side, 1};
        wgpuQueueWriteTexture(queue, &to, w + 9, (size_t)(n - 9) * 4, &from, &size);
        return true;
    }
    case OP_VIEW: {
        if (!(t = find(w[1], TEXTURE)) || !t->texture) return fail("a view is of no texture");
        WGPUTextureViewDescriptor v = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
        v.dimension = shape(w[2]);
        v.baseMipLevel = w[3];
        v.mipLevelCount = w[4];
        v.baseArrayLayer = w[5];
        v.arrayLayerCount = w[6];
        WGPUTextureView view = wgpuTextureCreateView(t->texture, &v);
        t = make(w[0], TEXTURE);
        t->texture = NULL;
        t->view = view;
        return true;
    }
    case OP_SAMPLER: {
        static const WGPUAddressMode wraps[] = {WGPUAddressMode_ClampToEdge, WGPUAddressMode_Repeat, WGPUAddressMode_MirrorRepeat};
        WGPUSamplerDescriptor d = WGPU_SAMPLER_DESCRIPTOR_INIT;
        d.addressModeU = d.addressModeV = d.addressModeW = wraps[w[1]];
        d.magFilter = d.minFilter = w[2] ? WGPUFilterMode_Linear : WGPUFilterMode_Nearest;
        d.mipmapFilter = w[2] ? WGPUMipmapFilterMode_Linear : WGPUMipmapFilterMode_Nearest;
        d.maxAnisotropy = (uint16_t)w[3];
        if (w[4] != NONE) d.compare = compare[w[4]];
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
        if ((n - 1) / 3 > MAX_SLOTS) return fail("a layout has too many places");
        add_layout(w, (n - 1) / 3);
        return true;
    case OP_BIND_GROUP: return (n - 2) / 3 <= MAX_SLOTS ? add_bind_group(w, (n - 2) / 3) : fail("a bind group holds too much");
    case OP_PIPELINE: return add_pipeline(w, w + n);
    case OP_COMPUTE_PIPELINE: return add_compute_pipeline(w, n);
    case OP_TIME: start_timing(); return true;
    case OP_CHECK_BEGIN: {
        if (open_check) return fail("a check begins inside another");
        Check *c = calloc(1, sizeof *c);
        if (!c) abort();
        c->request = w[0];
        c->user_line = w[1];
        c->next = checks;
        checks = c;
        open_check = c;
        wgpuDevicePushErrorScope(device, WGPUErrorFilter_Validation);
        return true;
    }
    case OP_CHECK_END: {
        if (!open_check || open_check->request != w[0]) return fail("a check ends that did not begin");
        Check *c = open_check;
        open_check = NULL;
        WGPUPopErrorScopeCallbackInfo got = WGPU_POP_ERROR_SCOPE_CALLBACK_INFO_INIT;
        got.mode = WGPUCallbackMode_AllowProcessEvents;
        got.callback = on_scope;
        got.userdata1 = c;
        wgpuDevicePopErrorScope(device, got);
        return true;
    }
    case OP_FREE:
        if (w[0] < things_len) let_go(&things[w[0]]);
        return true;
    }
    return fail("the stream makes something its player does not know");
}

static bool copy_texture(const uint32_t *w) {
    Thing *a = find(w[0], TEXTURE), *b = find(w[2], TEXTURE);
    if (!a || !b || !a->texture || !b->texture) return fail("a copy is not between textures");
    WGPUTexelCopyTextureInfo from = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT, to = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    from.texture = a->texture;
    from.origin.z = w[1];
    to.texture = b->texture;
    to.origin.z = w[3];
    WGPUExtent3D size = {w[4], w[5], 1};
    wgpuCommandEncoderCopyTextureToTexture(now.encoder, &from, &to, &size);
    return true;
}

static bool compute_step(uint32_t op, const uint32_t *w, uint32_t n) {
    Thing *t;
    switch (op) {
    case OP_SET_PIPELINE:
        if (!(t = find(w[0], COMPUTE_PIPELINE))) return false;
        wgpuComputePassEncoderSetPipeline(now.compute, t->compute);
        return true;
    case OP_SET_BIND_GROUP:
        if (!(t = find(w[1], BIND_GROUP))) return false;
        wgpuComputePassEncoderSetBindGroup(now.compute, w[0], t->group, n - 2, w + 2);
        return true;
    case OP_DISPATCH: wgpuComputePassEncoderDispatchWorkgroups(now.compute, w[0], w[1], w[2]); return true;
    case OP_DISPATCH_INDIRECT:
        if (!(t = find(w[0], BUFFER))) return false;
        wgpuComputePassEncoderDispatchWorkgroupsIndirect(now.compute, t->buffer, w[1]);
        return true;
    case OP_END_COMPUTE:
        wgpuComputePassEncoderEnd(now.compute);
        wgpuComputePassEncoderRelease(now.compute);
        now.compute = NULL;
        return true;
    }
    return fail("a compute pass has an operation its player does not know");
}

static bool draw_step(uint32_t op, const uint32_t *w, uint32_t n) {
    Thing *t, *u;
    if (now.compute) return compute_step(op, w, n);
    if (!now.pass) {
        switch (op) {
        case OP_LABEL: now.label = (WGPUStringView){(const char *)(w + 1), w[0]}; return true;
        case OP_COPY_BUFFER:
            if (!(t = find(w[0], BUFFER)) || !(u = find(w[2], BUFFER))) return false;
            wgpuCommandEncoderCopyBufferToBuffer(now.encoder, t->buffer, w[1], u->buffer, w[3], w[4]);
            return true;
        case OP_COPY_TEXTURE: return copy_texture(w);
        case OP_READ_BUFFER: {
            if (!(t = find(w[1], BUFFER))) return false;
            Reading *r = reading(w[3]);
            r->request = w[0];
            wgpuCommandEncoderCopyBufferToBuffer(now.encoder, t->buffer, w[2], r->buffer, 0, w[3]);
            return true;
        }
        case OP_BEGIN_PASS: return begin_pass(w) || fail("a pass has nothing to draw into");
        case OP_BEGIN_COMPUTE: {
            WGPUComputePassDescriptor d = WGPU_COMPUTE_PASS_DESCRIPTOR_INIT;
            d.label = now.label;
            d.timestampWrites = time_pass();
            now.compute = wgpuCommandEncoderBeginComputePass(now.encoder, &d);
            return true;
        }
        }
        return fail("the stream draws outside a pass");
    }
    switch (op) {
    case OP_SET_PIPELINE:
        if (!(t = find(w[0], PIPELINE))) return false;
        wgpuRenderPassEncoderSetPipeline(now.pass, t->pipeline);
        return true;
    case OP_SET_BIND_GROUP:
        if (!(t = find(w[1], BIND_GROUP))) return false;
        wgpuRenderPassEncoderSetBindGroup(now.pass, w[0], t->group, n - 2, w + 2);
        return true;
    case OP_SET_VERTICES:
        if (!(t = find(w[1], BUFFER))) return false;
        wgpuRenderPassEncoderSetVertexBuffer(now.pass, w[0], t->buffer, w[2], WGPU_WHOLE_SIZE);
        return true;
    case OP_SET_INDICES:
        if (!(t = find(w[0], BUFFER))) return false;
        wgpuRenderPassEncoderSetIndexBuffer(now.pass, t->buffer, WGPUIndexFormat_Uint32, w[1], WGPU_WHOLE_SIZE);
        return true;
    case OP_DRAW: wgpuRenderPassEncoderDraw(now.pass, w[0], w[2], 0, w[1]); return true;
    case OP_DRAW_INDEXED: wgpuRenderPassEncoderDrawIndexed(now.pass, w[0], w[1], w[2], 0, w[3]); return true;
    case OP_DRAW_INDIRECT: case OP_DRAW_INDEXED_INDIRECT:
        if (!(t = find(w[0], BUFFER))) return false;
        if (op == OP_DRAW_INDIRECT) wgpuRenderPassEncoderDrawIndirect(now.pass, t->buffer, w[1]);
        else wgpuRenderPassEncoderDrawIndexedIndirect(now.pass, t->buffer, w[1]);
        return true;
    case OP_SCISSOR: wgpuRenderPassEncoderSetScissorRect(now.pass, w[0], w[1], w[2], w[3]); return true;
    case OP_VIEWPORT: wgpuRenderPassEncoderSetViewport(now.pass, real(w[0]), real(w[1]), real(w[2]), real(w[3]), 0, 1); return true;
    case OP_END_PASS:
        wgpuRenderPassEncoderEnd(now.pass);
        wgpuRenderPassEncoderRelease(now.pass);
        now.pass = NULL;
        return true;
    }
    return fail("a pass has an operation its player does not know");
}

static bool walk(const uint32_t *words, size_t n, bool (*step)(uint32_t, const uint32_t *, uint32_t)) {
    for (size_t at = 0; at < n; at += 2 + words[at + 1]) {
        if (n - at < 2 || words[at + 1] > n - at - 2) return fail("the stream ends inside a command");
        if (!step(words[at], words + at + 2, words[at + 1])) return false;
    }
    return true;
}

// Plays a stream whose picture is `width` by `height`, and shows it.
uint32_t artery_play(const uint32_t *making, size_t making_len, const uint32_t *drawing, size_t drawing_len, const uint32_t *freeing,
    size_t freeing_len, uint32_t width, uint32_t height) {
    if ((width != screen_width || height != screen_height) && !size_screen(width, height)) return 0;
    now.encoder = wgpuDeviceCreateCommandEncoder(device, NULL);
    bool good = walk(making, making_len, make_step) && walk(drawing, drawing_len, draw_step);
    if (now.pass) wgpuRenderPassEncoderRelease(now.pass);
    if (now.compute) wgpuComputePassEncoderRelease(now.compute);
    now.pass = NULL;
    now.compute = NULL;
    if (good && !error[0]) {
        finish_timing();
        WGPUCommandBuffer commands = wgpuCommandEncoderFinish(now.encoder, NULL);
        wgpuQueueSubmit(queue, 1, &commands);
        wgpuCommandBufferRelease(commands);
        fetch_readings();
        good = walk(freeing, freeing_len, make_step);
    }
    wgpuCommandEncoderRelease(now.encoder);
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

// Whether to wait for the screen, from the next picture on.
void artery_vsync(uint32_t on) {
    WGPUPresentMode mode = on ? WGPUPresentMode_Fifo : unsynced_mode;
    // The next picture sizes the screen anew.
    if (mode != present_mode) screen_width = 0;
    present_mode = mode;
}

void artery_close(void) {
    // What is still on its way back from the GPU arrives before its place is freed.
    if (device) wgpuDevicePoll(device, true, NULL);
    for (uint32_t i = 0; i < things_len; i++) let_go(&things[i]);
    free(things);
    for (Reading *r = readings, *next; r; r = next) {
        next = r->next;
        wgpuBufferRelease(r->buffer);
        free(r->labels);
        free(r);
    }
    free(told);
    if (shown) wgpuTextureRelease(shown);
    while (checks) {
        Check *next = checks->next;
        free(checks->why);
        free(checks);
        checks = next;
    }
    open_check = NULL;
    if (timing.times) {
        wgpuQuerySetRelease(timing.times);
        wgpuBufferRelease(timing.ticks);
    }
    if (picture) wgpuTextureRelease(picture);
    if (surface) wgpuSurfaceRelease(surface);
    if (queue) wgpuQueueRelease(queue);
    if (device) wgpuDeviceRelease(device);
    if (adapter) wgpuAdapterRelease(adapter);
    if (instance) wgpuInstanceRelease(instance);
    // Nothing of this is left for the next one that opens.
    things = NULL;
    readings = NULL;
    told = NULL;
    told_len = told_room = 0;
    things_len = held_len = screen_width = screen_height = 0;
    memset(&timing, 0, sizeof timing);
    memset(&now, 0, sizeof now);
    picture = shown = NULL;
    surface = NULL;
    queue = NULL;
    device = NULL;
    adapter = NULL;
    instance = NULL;
    present_mode = unsynced_mode = WGPUPresentMode_Fifo;
    error[0] = 0;
}
