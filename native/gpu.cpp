#include <cstring>
#include "gpu.hpp"

#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <aurora/aurora.h>
#include <aurora/webgpu.hpp>
#include <aurora/gfx.h>
#include <magic_enum.hpp>
#include <webgpu/webgpu_cpp.h>

#include "../gx/gx.hpp"
#include "../gfx/frame.hpp"
#include "../gfx/recording.hpp"
#include "../gfx/render_worker.hpp"
#include "../internal.hpp"
#include "../window.hpp"
#include "gpu_prof.hpp"

#ifdef WEBGPU_DAWN
#include "../dawn/TracyPlatform.hpp"
#include <dawn/native/DawnNative.h>
#endif

namespace aurora::gx {
void clear_copy_texture_cache() noexcept;
} // namespace aurora::gx
namespace aurora::gfx {
void clear_offscreen_cache();
} // namespace aurora::gfx

extern "C" void aurora_fh_set_fsr(int on);
namespace aurora::gfx { void fh_texlog(const char* kind, const char* label, uint32_t w, uint32_t h); }
namespace aurora::webgpu {
static Module Log("aurora::gpu");

wgpu::Device g_device;
wgpu::Queue g_queue;
wgpu::Surface g_surface;
wgpu::BackendType g_backendType;
bool g_gxClipInFragment = false;
GraphicsConfig g_graphicsConfig;
TextureWithSampler g_frameBuffer;
TextureWithSampler g_frameBufferResolved;
TextureWithSampler g_depthBuffer;
TextureWithSampler g_normalBuffer;

// EFB -> XFB copy pipeline
static wgpu::BindGroupLayout g_CopyBindGroupLayout;
wgpu::RenderPipeline g_CopyPipeline;
wgpu::RenderPipeline g_CopyPremultipliedAlphaPipeline;
wgpu::BindGroup g_CopyBindGroup;
static AuroraSampler g_Resampler = SAMPLER_BILINEAR;
static wgpu::BindGroupLayout g_ResampleBindGroupLayout;
static wgpu::RenderPipeline g_ResamplePipeline;
static wgpu::RenderPipeline g_ResampleEasuPipeline;
static wgpu::RenderPipeline g_ResampleRcasPipeline;
static TextureWithSampler g_fsrEasuBuffer;
// FSR on/off: starts from FOXHOLLOW_UPSCALER, can be flipped live from the in-game menu.
static std::atomic<int> g_fhFsr{-1};
static std::atomic<int> g_fhPhotoFilter{-1};  // photo mode's look while it is open; -1 = photo mode is not choosing
static std::atomic<int> g_fhFilterStrength{70};  // percent, how much of the filter is mixed in
static std::atomic<int> g_fhGameFilter{0};
static std::atomic<int> g_fhFilter2{0};          // second slot: a colour look laid over the first; id * 32 + strength / 5    // the Screen Filter setting for normal play
static bool fh_fsr_enabled() noexcept {
  int v = g_fhFsr.load(std::memory_order_relaxed);
  if (v < 0) {
    const char* e = std::getenv("FOXHOLLOW_UPSCALER");
    v = e == nullptr ? 0 : (std::strcmp(e, "fsr") == 0 ? 1 : (std::strcmp(e, "lite") == 0 ? 2 : 0));
    g_fhFsr.store(v, std::memory_order_relaxed);
  }
  return v != 0;
}
static wgpu::Buffer g_ResampleUniformBuffer;
static wgpu::Buffer g_ResampleUniformBuffer2;  // for Filter 2 when it runs as its own pass
static TextureWithSampler g_resampledFrameBuffer;

static wgpu::Adapter g_adapter;
wgpu::Instance g_instance;
wgpu::AdapterInfo g_adapterInfo;
static wgpu::SurfaceCapabilities g_surfaceCapabilities;
bool g_hasCoreFeatures = false;
bool g_dualSourceBlendingSupported = false;
bool g_gxClipEmulationSupported = false;
bool g_bcTexturesSupported = false;
bool g_astcTexturesSupported = false;
bool g_textureComponentSwizzleSupported = false;
static std::atomic_bool g_initialized = false;
static std::atomic_bool g_vsyncEnabled = true;

namespace {

AuroraLogLevel wgpu_log_level(wgpu::LoggingType type) {
  switch (type) {
  case wgpu::LoggingType::Verbose:
    return LOG_DEBUG;
  case wgpu::LoggingType::Info:
    return LOG_INFO;
  case wgpu::LoggingType::Warning:
    return LOG_WARNING;
  case wgpu::LoggingType::Error:
    return LOG_ERROR;
  default:
    return LOG_FATAL;
  }
}

void wgpu_log(wgpu::LoggingType type, wgpu::StringView message) {
  Log.report(wgpu_log_level(type), "WebGPU message: {}", message);
}

struct ResampleUniformBlock {
  uint32_t samplerMode = 0;
  float frameWidth = 0.f;
  float frameHeight = 0.f;
  float rcasSharpness = 0.f;  // FSR RCAS: exp2(-stops)
  float easuCon[16] = {};     // FSR EASU con0..con3
  float origin[2] = {};       // target-pixel origin of the drawn area (non-zero when drawing straight into the letterboxed swapchain)
  float pad[2] = {};
};

constexpr std::string_view resampleShaderSource = R"(
struct Uniforms {
    sampler_mode: u32,
    frame_width: f32,
    frame_height: f32,
    rcas_sharpness: f32,
    con0: vec4<f32>,
    con1: vec4<f32>,
    con2: vec4<f32>,
    con3: vec4<f32>,
    origin: vec2<f32>,
    pad: vec2<f32>,
};

struct VertexOutput {
    @builtin(position) position: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

@group(0) @binding(0) var<uniform> uniforms: Uniforms;
@group(0) @binding(1) var s: sampler;
@group(0) @binding(2) var t: texture_2d<f32>;

var<private> pos: array<vec2<f32>, 3> = array<vec2<f32>, 3>(
    vec2(-1.0, 1.0),
    vec2(-1.0, -3.0),
    vec2(3.0, 1.0),
);
var<private> uvs: array<vec2<f32>, 3> = array<vec2<f32>, 3>(
    vec2(0.0, 0.0),
    vec2(0.0, 2.0),
    vec2(2.0, 0.0),
);

@vertex
fn vs_main(@builtin(vertex_index) vtxIdx: u32) -> VertexOutput {
    var out: VertexOutput;
    out.position = vec4<f32>(pos[vtxIdx], 0.0, 1.0);
    out.uv = uvs[vtxIdx];
    return out;
}

// BEGIN AREA SAMPLER REGION

fn sample_by_pixel(pixel: vec2<i32>) -> vec4<f32> {
    let source_dims = textureDimensions(t);
    let max_coord = vec2<i32>(source_dims) - vec2<i32>(1, 1);
    let coord = clamp(pixel, vec2<i32>(0, 0), max_coord);
    return textureLoad(t, coord, 0);
}

fn sample_area(frag_position: vec4<f32>) -> vec4<f32> {
    let source_size = vec2<f32>(textureDimensions(t));
    let target_size = max(vec2<f32>(uniforms.frame_width, uniforms.frame_height), vec2<f32>(1.0, 1.0));

    let source_min = clamp((frag_position.xy - vec2<f32>(0.5, 0.5)) / target_size,
                           vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 1.0)) * source_size;
    let source_max = clamp((frag_position.xy + vec2<f32>(0.5, 0.5)) / target_size,
                           vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 1.0)) * source_size;

    let first_pixel = vec2<i32>(floor(source_min));
    let last_pixel = vec2<i32>(ceil(source_max));
    let max_iterations: i32 = 16;

    var avg_color = vec4<f32>(0.0, 0.0, 0.0, 0.0);
    var total_weight = 0.0;

    for (var iy: i32 = 0; iy < max_iterations; iy = iy + 1) {
        let source_y = first_pixel.y + iy;
        if (source_y < last_pixel.y) {
            let y0 = f32(source_y);
            let weight_y = max(min(source_max.y, y0 + 1.0) - max(source_min.y, y0), 0.0);

            for (var ix: i32 = 0; ix < max_iterations; ix = ix + 1) {
                let source_x = first_pixel.x + ix;
                if (source_x < last_pixel.x) {
                    let x0 = f32(source_x);
                    let weight_x = max(min(source_max.x, x0 + 1.0) - max(source_min.x, x0), 0.0);
                    let weight = weight_x * weight_y;
                    avg_color += weight * sample_by_pixel(vec2<i32>(source_x, source_y));
                    total_weight += weight;
                }
            }
        }
    }

    return avg_color / max(total_weight, 0.000001);
}

// END AREA SAMPLER REGION

// BEGIN FSR 1 REGION
// Port of AMD FidelityFX Super Resolution 1.0 (EASU upscale + RCAS sharpen), ffx_fsr1.h, MIT license.
// Copyright (c) 2021 Advanced Micro Devices, Inc. All rights reserved.

fn fsr_luma(c: vec3<f32>) -> f32 { return c.b * 0.5 + (c.r * 0.5 + c.g); }

fn easu_set(dir: ptr<function, vec2<f32>>, len: ptr<function, f32>, w: f32,
            lA: f32, lB: f32, lC: f32, lD: f32, lE: f32) {
    let dc = lD - lC;
    let cb = lC - lB;
    var lenX = 1.0 / max(max(abs(dc), abs(cb)), 1.0 / 32768.0);
    let dirX = lD - lB;
    (*dir).x += dirX * w;
    lenX = clamp(abs(dirX) * lenX, 0.0, 1.0);
    lenX *= lenX;
    *len += lenX * w;
    let ec = lE - lC;
    let ca = lC - lA;
    var lenY = 1.0 / max(max(abs(ec), abs(ca)), 1.0 / 32768.0);
    let dirY = lE - lA;
    (*dir).y += dirY * w;
    lenY = clamp(abs(dirY) * lenY, 0.0, 1.0);
    lenY *= lenY;
    *len += lenY * w;
}

fn easu_tap(aC: ptr<function, vec3<f32>>, aW: ptr<function, f32>, off: vec2<f32>, dir: vec2<f32>,
            len: vec2<f32>, lob: f32, clp: f32, c: vec3<f32>) {
    var v = vec2<f32>(off.x * dir.x + off.y * dir.y, off.x * (-dir.y) + off.y * dir.x);
    v *= len;
    let d2 = min(v.x * v.x + v.y * v.y, clp);
    var wB = (2.0 / 5.0) * d2 - 1.0;
    var wA = lob * d2 - 1.0;
    wB *= wB;
    wA *= wA;
    wB = (25.0 / 16.0) * wB - (25.0 / 16.0 - 1.0);
    let w = wB * wA;
    *aC += c * w;
    *aW += w;
}

@fragment
fn fs_easu(in: VertexOutput) -> @location(0) vec4<f32> {
    let ip = floor(in.position.xy);
    var pp = ip * uniforms.con0.xy + uniforms.con0.zw;
    let fp = floor(pp);
    pp -= fp;
    let p0 = fp * uniforms.con1.xy + uniforms.con1.zw;
    let p1 = p0 + uniforms.con2.xy;
    let p2 = p0 + uniforms.con2.zw;
    let p3 = p0 + uniforms.con3.xy;
    let bczzR = textureGather(0, t, s, p0);
    let bczzG = textureGather(1, t, s, p0);
    let bczzB = textureGather(2, t, s, p0);
    let ijfeR = textureGather(0, t, s, p1);
    let ijfeG = textureGather(1, t, s, p1);
    let ijfeB = textureGather(2, t, s, p1);
    let klhgR = textureGather(0, t, s, p2);
    let klhgG = textureGather(1, t, s, p2);
    let klhgB = textureGather(2, t, s, p2);
    let zzonR = textureGather(0, t, s, p3);
    let zzonG = textureGather(1, t, s, p3);
    let zzonB = textureGather(2, t, s, p3);
    let bczzL = bczzB * 0.5 + (bczzR * 0.5 + bczzG);
    let ijfeL = ijfeB * 0.5 + (ijfeR * 0.5 + ijfeG);
    let klhgL = klhgB * 0.5 + (klhgR * 0.5 + klhgG);
    let zzonL = zzonB * 0.5 + (zzonR * 0.5 + zzonG);
    let bL = bczzL.x; let cL = bczzL.y;
    let iL = ijfeL.x; let jL = ijfeL.y; let fL = ijfeL.z; let eL = ijfeL.w;
    let kL = klhgL.x; let lL = klhgL.y; let hL = klhgL.z; let gL = klhgL.w;
    let oL = zzonL.z; let nL = zzonL.w;

    var dir = vec2<f32>(0.0);
    var len = 0.0;
    easu_set(&dir, &len, (1.0 - pp.x) * (1.0 - pp.y), bL, eL, fL, gL, jL);
    easu_set(&dir, &len, pp.x * (1.0 - pp.y), cL, fL, gL, hL, kL);
    easu_set(&dir, &len, (1.0 - pp.x) * pp.y, fL, iL, jL, kL, nL);
    easu_set(&dir, &len, pp.x * pp.y, gL, jL, kL, lL, oL);

    let dir2 = dir * dir;
    var dirR = dir2.x + dir2.y;
    let zro = dirR < (1.0 / 32768.0);
    dirR = select(inverseSqrt(dirR), 1.0, zro);
    dir.x = select(dir.x, 1.0, zro);
    dir *= vec2<f32>(dirR);
    len = len * 0.5;
    len *= len;
    let stretch = (dir.x * dir.x + dir.y * dir.y) / max(abs(dir.x), abs(dir.y));
    let len2 = vec2<f32>(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
    let lob = 0.5 + ((1.0 / 4.0 - 0.04) - 0.5) * len;
    let clp = 1.0 / lob;

    let bC = vec3<f32>(bczzR.x, bczzG.x, bczzB.x);
    let cC = vec3<f32>(bczzR.y, bczzG.y, bczzB.y);
    let iC = vec3<f32>(ijfeR.x, ijfeG.x, ijfeB.x);
    let jC = vec3<f32>(ijfeR.y, ijfeG.y, ijfeB.y);
    let fC = vec3<f32>(ijfeR.z, ijfeG.z, ijfeB.z);
    let eC = vec3<f32>(ijfeR.w, ijfeG.w, ijfeB.w);
    let kC = vec3<f32>(klhgR.x, klhgG.x, klhgB.x);
    let lC = vec3<f32>(klhgR.y, klhgG.y, klhgB.y);
    let hC = vec3<f32>(klhgR.z, klhgG.z, klhgB.z);
    let gC = vec3<f32>(klhgR.w, klhgG.w, klhgB.w);
    let oC = vec3<f32>(zzonR.z, zzonG.z, zzonB.z);
    let nC = vec3<f32>(zzonR.w, zzonG.w, zzonB.w);

    let min4 = min(min(fC, gC), min(jC, kC));
    let max4 = max(max(fC, gC), max(jC, kC));
    var aC = vec3<f32>(0.0);
    var aW = 0.0;
    easu_tap(&aC, &aW, vec2<f32>(0.0, -1.0) - pp, dir, len2, lob, clp, bC);
    easu_tap(&aC, &aW, vec2<f32>(1.0, -1.0) - pp, dir, len2, lob, clp, cC);
    easu_tap(&aC, &aW, vec2<f32>(-1.0, 1.0) - pp, dir, len2, lob, clp, iC);
    easu_tap(&aC, &aW, vec2<f32>(0.0, 1.0) - pp, dir, len2, lob, clp, jC);
    easu_tap(&aC, &aW, vec2<f32>(0.0, 0.0) - pp, dir, len2, lob, clp, fC);
    easu_tap(&aC, &aW, vec2<f32>(-1.0, 0.0) - pp, dir, len2, lob, clp, eC);
    easu_tap(&aC, &aW, vec2<f32>(1.0, 1.0) - pp, dir, len2, lob, clp, kC);
    easu_tap(&aC, &aW, vec2<f32>(2.0, 1.0) - pp, dir, len2, lob, clp, lC);
    easu_tap(&aC, &aW, vec2<f32>(2.0, 0.0) - pp, dir, len2, lob, clp, hC);
    easu_tap(&aC, &aW, vec2<f32>(1.0, 0.0) - pp, dir, len2, lob, clp, gC);
    easu_tap(&aC, &aW, vec2<f32>(1.0, 2.0) - pp, dir, len2, lob, clp, oC);
    easu_tap(&aC, &aW, vec2<f32>(0.0, 2.0) - pp, dir, len2, lob, clp, nC);
    let pix = min(max4, max(min4, aC / max(aW, 1e-6)));
    return vec4<f32>(pix, 1.0);
}

fn rcas_load(p: vec2<i32>) -> vec3<f32> {
    let maxc = vec2<i32>(textureDimensions(t)) - vec2<i32>(1, 1);
    return textureLoad(t, clamp(p, vec2<i32>(0, 0), maxc), 0).rgb;
}

@fragment
fn fs_rcas(in: VertexOutput) -> @location(0) vec4<f32> {
    let sp = vec2<i32>(floor(in.position.xy));
    let b = rcas_load(sp + vec2<i32>(0, -1));
    let d = rcas_load(sp + vec2<i32>(-1, 0));
    let e = rcas_load(sp);
    let f = rcas_load(sp + vec2<i32>(1, 0));
    let h = rcas_load(sp + vec2<i32>(0, 1));
    let bL = fsr_luma(b); let dL = fsr_luma(d); let eL = fsr_luma(e); let fL = fsr_luma(f); let hL = fsr_luma(h);
    // Noise detection: soften the sharpening on grain/dither so it isn't amplified.
    var nz = 0.25 * bL + 0.25 * dL + 0.25 * fL + 0.25 * hL - eL;
    let rangeL = max(max(max(bL, dL), max(eL, fL)), hL) - min(min(min(bL, dL), min(eL, fL)), hL);
    nz = clamp(abs(nz) / max(rangeL, 1e-5), 0.0, 1.0);
    nz = -0.5 * nz + 1.0;
    let mn4 = min(min(b, d), min(f, h));
    let mx4 = max(max(b, d), max(f, h));
    let hitMin = min(mn4, e) / max(4.0 * mx4, vec3<f32>(1e-5));
    let hitMax = (1.0 - max(mx4, e)) / min(4.0 * mn4 - 4.0, vec3<f32>(-1e-5));
    let lobeRGB = max(-hitMin, hitMax);
    var lobe = max(-(0.25 - 1.0 / 16.0), min(max(max(lobeRGB.r, lobeRGB.g), lobeRGB.b), 0.0)) * uniforms.rcas_sharpness;
    lobe *= nz;
    let pix = (lobe * b + lobe * d + lobe * h + lobe * f + e) / (4.0 * lobe + 1.0);
    return vec4<f32>(pix, 1.0);
}

// END FSR 1 REGION

// BEGIN SGSR REGION
// Single-pass edge-adaptive upscaler in the style of Snapdragon Game Super Resolution v1 (Qualcomm, BSD-3-Clause):
// bilinear base + a 12-tap Lanczos-like correction of the luma (green) channel, only on edges. One full-screen pass,
// 1 bilinear sample + up to 5 single-channel gathers, so it costs about what plain bilinear does on Adreno/Mali.
// con0 = (1/inW, 1/inH, inW, inH). Gather components (WebGPU): x=(u0,v1) y=(u1,v1) z=(u1,v0) w=(u0,v0).
fn sgsr_w(dx: f32, dy: f32, c: f32, stdv: f32) -> vec2<f32> {
    let x = (dx * dx + dy * dy) * 0.55 + clamp(abs(c) * stdv, 0.0, 1.0);
    var wA = x - 4.0;
    let wB = x * wA - wA;
    wA *= wA;
    let w = wB * wA;
    return vec2<f32>(w, w * c);
}

fn fh_tap(uv: vec2<f32>) -> vec3<f32> { return textureSampleLevel(t, s, uv, 0.0).rgb; }
fn fh_luma(c: vec3<f32>) -> f32 { return dot(c, vec3<f32>(0.299, 0.587, 0.114)); }

// Screen filters, for normal play and photo mode (uniforms.pad.y = which one; 0 = none costs one compare).
// Ids are saved in settings: only ever add to the end.
// One slot: `packed` is id * 32 + strength in steps of 5%.
fn fh_filter(packed: i32, c_in: vec3<f32>, frag: vec2<f32>) -> vec3<f32> {
    let id = packed / 32;
    if (id == 0) {
        return c_in;
    }
    let k = f32(packed % 32) / 20.0;  // Filter Strength, 0..1
    var c = c_in;
    var base = c_in;                  // what the filter is mixed back into
    var mask = 1.0;
    let l = dot(c, vec3<f32>(0.299, 0.587, 0.114));
    var vig = 0.0;
    let uv = (frag - uniforms.origin) / vec2<f32>(uniforms.frame_width, uniforms.frame_height);
    // One step for the filters that look at neighbours: about a pixel and a half at 1080p, the same on any screen.
    let px = vec2<f32>(1.0 / uniforms.frame_width, 1.0 / uniforms.frame_height) * max(uniforms.frame_height / 720.0, 1.0);
    switch id {
        case 1 {  // Vivid
            c = mix(vec3<f32>(l), c, 1.38);
            c = (c - 0.5) * 1.08 + 0.5;
        }
        case 2 {  // Warm
            c = mix(vec3<f32>(l), c, 1.1) * vec3<f32>(1.09, 1.0, 0.86);
            vig = 0.18;
        }
        case 3 {  // Cool
            c = mix(vec3<f32>(l), c, 1.05) * vec3<f32>(0.88, 1.0, 1.13);
            vig = 0.18;
        }
        case 4 {  // Noir
            c = vec3<f32>((l - 0.5) * 1.25 + 0.5);
            vig = 0.42;
        }
        case 5 {  // Sepia
            c = mix(c, l * vec3<f32>(1.10, 0.92, 0.70), 0.88);
            vig = 0.34;
        }
        case 6 {  // Faded film
            c = mix(vec3<f32>(l), c, 0.72) * vec3<f32>(1.03, 1.0, 0.94);
            c = c * 0.86 + vec3<f32>(0.075, 0.07, 0.085);
            vig = 0.26;
        }
        case 7 {  // Dramatic
            c = mix(vec3<f32>(l), c, 0.85);
            c = (c - 0.5) * 1.34 + 0.5;
            vig = 0.5;
        }
        case 8 {  // Pastel
            c = mix(vec3<f32>(l), c, 0.68) * 0.9 + vec3<f32>(0.11);
        }
        case 9 {  // Handheld: four shades of green
            let q = floor(clamp((l - 0.5) * 1.15 + 0.5, 0.0, 0.999) * 4.0);
            if (q < 0.5) { c = vec3<f32>(0.06, 0.22, 0.06); }
            else if (q < 1.5) { c = vec3<f32>(0.19, 0.38, 0.19); }
            else if (q < 2.5) { c = vec3<f32>(0.55, 0.67, 0.06); }
            else { c = vec3<f32>(0.61, 0.74, 0.06); }
        }
        case 10 {  // Remaster: crisper detail, richer colour, a gentle contrast curve
            let n = (fh_tap(uv + vec2<f32>(px.x, 0.0)) + fh_tap(uv - vec2<f32>(px.x, 0.0))
                   + fh_tap(uv + vec2<f32>(0.0, px.y)) + fh_tap(uv - vec2<f32>(0.0, px.y))) * 0.25;
            c = clamp(c + (c - n) * 0.6, vec3<f32>(0.0), vec3<f32>(1.0));
            c = clamp(mix(vec3<f32>(l), c, 1.2), vec3<f32>(0.0), vec3<f32>(1.0));
            c = mix(c, c * c * (3.0 - 2.0 * c), 0.4);
        }
        case 11 {  // Glow: bright areas bleed soft light
            var g = vec3<f32>(0.0);
            for (var i = 0; i < 8; i++) {
                let a = f32(i) * 0.7853982;
                let r = select(4.0, 9.0, (i & 1) == 1);
                g += max(fh_tap(uv + vec2<f32>(cos(a), sin(a)) * px * r) - vec3<f32>(0.45), vec3<f32>(0.0));
            }
            g = g * (1.7 / 8.0);
            c = vec3<f32>(1.0) - (vec3<f32>(1.0) - c) * (vec3<f32>(1.0) - clamp(g, vec3<f32>(0.0), vec3<f32>(1.0)));
            c = mix(vec3<f32>(l), c, 1.1);
        }
        case 12 {  // Cinematic: teal shadows, warm highlights
            c = mix(vec3<f32>(l), c, 0.92);
            c += mix(vec3<f32>(-0.035, 0.02, 0.055), vec3<f32>(0.06, 0.02, -0.05), smoothstep(0.15, 0.8, l));
            c = (c - 0.5) * 1.16 + 0.5;
            vig = 0.38;
        }
        case 13 {  // Golden Hour
            c = mix(vec3<f32>(l), c, 1.12) * vec3<f32>(1.12, 1.02, 0.82);
            c += vec3<f32>(0.10, 0.05, 0.0) * smoothstep(0.5, 1.0, l);
            vig = 0.22;
        }
        case 14 {  // Toon: flat shading bands and ink outlines
            let ex = fh_luma(fh_tap(uv + vec2<f32>(px.x, 0.0))) - fh_luma(fh_tap(uv - vec2<f32>(px.x, 0.0)));
            let ey = fh_luma(fh_tap(uv + vec2<f32>(0.0, px.y))) - fh_luma(fh_tap(uv - vec2<f32>(0.0, px.y)));
            let e = smoothstep(0.07, 0.2, length(vec2<f32>(ex, ey)));
            let band = (floor(l * 5.0) + 0.6) / 5.0;
            c = mix(vec3<f32>(l), c, 1.3) * (band / max(l, 0.04));
            c *= 1.0 - e * 0.75;
        }
        case 15 {  // Sketch: pencil lines on paper with a wash of colour
            let ex = fh_luma(fh_tap(uv + vec2<f32>(px.x, 0.0))) - fh_luma(fh_tap(uv - vec2<f32>(px.x, 0.0)));
            let ey = fh_luma(fh_tap(uv + vec2<f32>(0.0, px.y))) - fh_luma(fh_tap(uv - vec2<f32>(0.0, px.y)));
            let e = smoothstep(0.03, 0.16, length(vec2<f32>(ex, ey)));
            let paper = vec3<f32>(0.96, 0.94, 0.88) * (0.72 + 0.28 * smoothstep(0.0, 0.6, l));
            c = mix(paper, c, 0.22) * (1.0 - e * 0.9);
        }
        case 16 {  // CRT: curved glass, thick scanlines, phosphor stripes, colour bleed, glow
            let cc = uv * 2.0 - vec2<f32>(1.0);
            let wuv = cc * (1.0 + 0.075 * dot(cc, cc)) / 1.075 * 0.5 + vec2<f32>(0.5);
            let edge = min(min(wuv.x, 1.0 - wuv.x), min(wuv.y, 1.0 - wuv.y));
            if (edge <= 0.0) {
                return vec3<f32>(0.0);
            }
            let bleed = vec2<f32>(px.x * 1.1, 0.0);
            let mid = fh_tap(wuv);
            let lft = fh_tap(wuv - bleed * 2.0);
            let rgt = fh_tap(wuv + bleed * 2.0);
            base = mid;
            mask = smoothstep(0.0, 0.012, edge);
            c = vec3<f32>(fh_tap(wuv + bleed).r, mid.g, fh_tap(wuv - bleed).b);
            c = mix(c, (lft + rgt) * 0.5, 0.3);                                   // soft horizontal smear
            c += max((lft + rgt + mid) / 3.0 - vec3<f32>(0.5), vec3<f32>(0.0)) * 0.35;  // glow off bright areas
            let lum = fh_luma(c);
            let period = max(floor(uniforms.frame_height / 240.0), 3.0);          // about 240 visible lines
            let beam = 0.5 + 0.5 * cos(6.2831853 * fract(wuv.y * uniforms.frame_height / period));
            c *= mix(0.22 + 0.3 * lum, 1.0, beam);                                // bright lines bloom wider
            let m = i32(frag.x) % 3;
            if (m == 0) { c *= vec3<f32>(1.3, 0.78, 0.78); }
            else if (m == 1) { c *= vec3<f32>(0.78, 1.3, 0.78); }
            else { c *= vec3<f32>(0.78, 0.78, 1.3); }
            c = c * 1.55;
            vig = 0.45;
        }
        case 17 {  // Pixel: chunky pixels and fewer colours
            let cell = max(floor(uniforms.frame_height / mix(540.0, 240.0, k)), 2.0);
            let snapped = (floor((frag - uniforms.origin) / cell) + vec2<f32>(0.5)) * cell
                          / vec2<f32>(uniforms.frame_width, uniforms.frame_height);
            c = fh_tap(snapped);
            base = c;
            c = mix(vec3<f32>(fh_luma(c)), c, 1.15);
            c = floor(clamp(c, vec3<f32>(0.0), vec3<f32>(1.0)) * 7.0 + vec3<f32>(0.5)) / 7.0;
        }
        case 18 {  // VHS: colour fringes, washed out, faint lines
            let off = vec2<f32>(px.x * 2.5, 0.0);
            c = vec3<f32>(fh_tap(uv + off).r, c.g, fh_tap(uv - off).b);
            c = mix(vec3<f32>(fh_luma(c)), c, 0.82) * 0.9 + vec3<f32>(0.06, 0.055, 0.07);
            let period = max(floor(uniforms.frame_height / 270.0), 2.0);
            c *= mix(1.0, 0.9, step(0.5, fract((frag.y - uniforms.origin.y) / period)));
            vig = 0.25;
        }
        case 19 {  // Night Vision
            let period = max(floor(uniforms.frame_height / 360.0), 2.0);
            let v = clamp(l * 1.6 + 0.04, 0.0, 1.0) * mix(1.0, 0.8, step(0.5, fract((frag.y - uniforms.origin.y) / period)));
            c = vec3<f32>(0.10, 1.0, 0.22) * v + vec3<f32>(0.25) * smoothstep(0.75, 1.0, v);
            vig = 0.65;
        }
        case 20 {  // Clarity: more local contrast and crisper detail, colours left alone
            var wide = vec3<f32>(0.0);
            for (var i = 0; i < 8; i++) {
                let a = f32(i) * 0.7853982 + 0.39;
                let r = select(4.0, 9.0, (i & 1) == 1);
                wide += fh_tap(uv + vec2<f32>(cos(a), sin(a)) * px * r);
            }
            wide = wide / 8.0;
            let near = (fh_tap(uv + vec2<f32>(px.x, 0.0)) + fh_tap(uv - vec2<f32>(px.x, 0.0))
                      + fh_tap(uv + vec2<f32>(0.0, px.y)) + fh_tap(uv - vec2<f32>(0.0, px.y))) * 0.25;
            let mids = 1.0 - 0.6 * abs(l * 2.0 - 1.0);   // leave deep shadows and highlights mostly alone
            c = c + (c - wide) * 0.6 * mids + (c - near) * 0.45;
        }
        default {}
    }
    if (vig > 0.0) {
        let d = distance(uv, vec2<f32>(0.5, 0.5)) * 1.41421;
        c *= 1.0 - vig * smoothstep(0.45, 1.0, d);
    }
    return mix(base, clamp(c, vec3<f32>(0.0), vec3<f32>(1.0)), k) * mask;
}

// Filter 1, then Filter 2 over its result. In one pass Filter 2 is only ever a colour look; a Filter 2 that reads
// neighbouring pixels gets a pass of its own (fh_filter_prepass) and arrives here alone, as slot 1.
fn fh_photo(c_in: vec3<f32>, frag: vec2<f32>) -> vec3<f32> {
    let packed = i32(uniforms.pad.y + 0.5);
    if (packed < 32) {
        return c_in;
    }
    return fh_filter(packed / 1024, fh_filter(packed % 1024, c_in, frag), frag);
}

@fragment
fn fs_sgsr(in: VertexOutput) -> @location(0) vec4<f32> {
    let texel = uniforms.con0.xy;
    let size = uniforms.con0.zw;
    let uv = (in.position.xy - uniforms.origin) / vec2<f32>(uniforms.frame_width, uniforms.frame_height);
    var rgb = textureSampleLevel(t, s, uv, 0.0).rgb;
    let src = uv * size - vec2<f32>(0.5, 0.5);
    let ip = floor(src);
    let f = src - ip;
    // inner 2x2: q.w=(0,0) q.z=(1,0) q.x=(0,1) q.y=(1,1)
    let q = textureGather(1, t, s, (ip + vec2<f32>(1.0, 1.0)) * texel);
    let qmax = max(max(q.x, q.y), max(q.z, q.w));
    let qmin = min(min(q.x, q.y), min(q.z, q.w));
    if (uniforms.pad.x > 1.5) {
        // Lite: push the bilinear result away from the 2x2 mean (unsharp), never past the 2x2 min/max: no halos.
        let m = (q.x + q.y + q.z + q.w) * 0.25;
        let dl = clamp((rgb.g - m) * 0.9, qmin - rgb.g, qmax - rgb.g);
        return vec4<f32>(fh_photo(clamp(rgb + vec3<f32>(dl), vec3<f32>(0.0), vec3<f32>(1.0)), in.position.xy), 1.0);
    }
    if (qmax - qmin <= 8.0 / 255.0) {
        return vec4<f32>(fh_photo(rgb, in.position.xy), 1.0);  // flat area: bilinear is already right
    }
    let L = textureGather(1, t, s, (ip + vec2<f32>(0.0, 1.0)) * texel);  // x=(-1,1) w=(-1,0)
    let R = textureGather(1, t, s, (ip + vec2<f32>(2.0, 1.0)) * texel);  // y=(2,1)  z=(2,0)
    let U = textureGather(1, t, s, (ip + vec2<f32>(1.0, 0.0)) * texel);  // z=(1,-1) w=(0,-1)
    let D = textureGather(1, t, s, (ip + vec2<f32>(1.0, 2.0)) * texel);  // x=(0,2)  y=(1,2)
    let mean = (q.x + q.y + q.z + q.w) * 0.25;
    let i00 = q.w - mean; let i10 = q.z - mean; let i01 = q.x - mean; let i11 = q.y - mean;
    let l0 = L.w - mean; let l1 = L.x - mean; let r0 = R.z - mean; let r1 = R.y - mean;
    let u0 = U.w - mean; let u1 = U.z - mean; let d0 = D.x - mean; let d1 = D.y - mean;
    let sum = abs(i00) + abs(i10) + abs(i01) + abs(i11) + abs(l0) + abs(l1) + abs(r0) + abs(r1) +
              abs(u0) + abs(u1) + abs(d0) + abs(d1);
    let sm = 10.14185 / max(sum, 1e-5);
    let stdv = sm * sm;
    var a = sgsr_w(0.0 - f.x, 0.0 - f.y, i00, stdv);
    a += sgsr_w(1.0 - f.x, 0.0 - f.y, i10, stdv);
    a += sgsr_w(0.0 - f.x, 1.0 - f.y, i01, stdv);
    a += sgsr_w(1.0 - f.x, 1.0 - f.y, i11, stdv);
    a += sgsr_w(-1.0 - f.x, 0.0 - f.y, l0, stdv);
    a += sgsr_w(-1.0 - f.x, 1.0 - f.y, l1, stdv);
    a += sgsr_w(2.0 - f.x, 0.0 - f.y, r0, stdv);
    a += sgsr_w(2.0 - f.x, 1.0 - f.y, r1, stdv);
    a += sgsr_w(0.0 - f.x, -1.0 - f.y, u0, stdv);
    a += sgsr_w(1.0 - f.x, -1.0 - f.y, u1, stdv);
    a += sgsr_w(0.0 - f.x, 2.0 - f.y, d0, stdv);
    a += sgsr_w(1.0 - f.x, 2.0 - f.y, d1, stdv);
    if (abs(a.x) < 1e-5) {
        return vec4<f32>(fh_photo(rgb, in.position.xy), 1.0);
    }
    let finalY = clamp(uniforms.rcas_sharpness * (a.y / a.x), qmin - mean, qmax - mean);
    let delta = clamp(finalY - (rgb.g - mean), -23.0 / 255.0, 23.0 / 255.0);
    rgb = clamp(rgb + vec3<f32>(delta), vec3<f32>(0.0), vec3<f32>(1.0));
    return vec4<f32>(fh_photo(rgb, in.position.xy), 1.0);
}
// END SGSR REGION

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4<f32> {
    var color = textureSample(t, s, in.uv);
    if (uniforms.sampler_mode == 1u) {
        color = sample_area(in.position - vec4<f32>(uniforms.origin, 0.0, 0.0));
    }
    return vec4(fh_photo(color.rgb, in.position.xy), 1.0);
}
)"sv;

wgpu::TextureFormat to_linear(wgpu::TextureFormat format) {
  if (format == wgpu::TextureFormat::RGBA8UnormSrgb) {
    return wgpu::TextureFormat::RGBA8Unorm;
  }
  if (format == wgpu::TextureFormat::BGRA8UnormSrgb) {
    return wgpu::TextureFormat::BGRA8Unorm;
  }
  return format;
}

wgpu::TextureFormat best_surface_format() {
  if (g_surfaceCapabilities.formatCount == 0) {
    return wgpu::TextureFormat::Undefined;
  }
  for (size_t i = 0; i < g_surfaceCapabilities.formatCount; ++i) {
    const auto format = to_linear(g_surfaceCapabilities.formats[i]);
    if (format == wgpu::TextureFormat::RGBA8Unorm || format == wgpu::TextureFormat::BGRA8Unorm) {
      return format;
    }
  }
  return g_surfaceCapabilities.formats[0];
}

uint32_t sampler_mode(AuroraSampler sampler) noexcept {
  switch (sampler) {
  case SAMPLER_AREA:
    return 1;
  case SAMPLER_BILINEAR:
  default:
    return 0;
  }
}

uint32_t viewport_extent(float value) noexcept {
  return std::max(1u, static_cast<uint32_t>(std::lround(std::max(value, 1.f))));
}

} // namespace

bool vsync_enabled() noexcept { return g_vsyncEnabled.load(std::memory_order_acquire); }

wgpu::PresentMode select_present_mode(const wgpu::SurfaceCapabilities& capabilities) noexcept {
  const auto supports = [&capabilities](const wgpu::PresentMode candidate) {
    for (size_t i = 0; i < capabilities.presentModeCount; ++i) {
      if (capabilities.presentModes[i] == candidate) {
        return true;
      }
    }
    return false;
  };
  if (const char* force = std::getenv("FOXHOLLOW_PRESENT_MODE"); force != nullptr && force[0] != '\0') {
    // Diagnostic override: fifo | relaxed | mailbox | immediate
    const std::string_view f{force};
    const auto want = f == "fifo" ? wgpu::PresentMode::Fifo : f == "relaxed" ? wgpu::PresentMode::FifoRelaxed
                      : f == "immediate" ? wgpu::PresentMode::Immediate : wgpu::PresentMode::Mailbox;
    if (supports(want)) return want;
  }
#ifdef _WIN32
  if (g_backendType == wgpu::BackendType::Vulkan) {
    // Vulkan on Windows: when the window covers the whole screen the driver takes the display over, and in that
    // state Mailbox and Immediate swapchains leak about 1 GB of video memory per second (measured on NVIDIA:
    // 2 GB -> 22 GB in 20 s, then the GPU pegs and the game stutters). Fifo does not leak, and with the frame
    // limiter at or below the refresh rate it rarely blocks. V-Sync off still gets Immediate in a window.
    if (!vsync_enabled() && !window::get_fullscreen() && supports(wgpu::PresentMode::Immediate)) {
      return wgpu::PresentMode::Immediate;
    }
    return wgpu::PresentMode::Fifo;
  }
#endif
  if (vsync_enabled()) {
    // Fifo blocks presentation until scanout, which stalls the render worker and starves the
    // frame/staging pools. Mailbox is equally tear-free but lets the worker keep draining.
    if (g_backendType != wgpu::BackendType::Metal && supports(wgpu::PresentMode::Mailbox)) {
      return wgpu::PresentMode::Mailbox;
    }
    if (supports(wgpu::PresentMode::FifoRelaxed)) {
      return wgpu::PresentMode::FifoRelaxed;
    }
  } else {
    // Dawn only disables CAMetalLayer displaySyncEnabled for Immediate on Metal
    if (g_backendType != wgpu::BackendType::Metal && supports(wgpu::PresentMode::Mailbox)) {
      return wgpu::PresentMode::Mailbox;
    }
    if (supports(wgpu::PresentMode::Immediate)) {
      return wgpu::PresentMode::Immediate;
    }
  }
  return wgpu::PresentMode::Fifo;
}

TextureWithSampler create_render_texture(uint32_t width, uint32_t height, bool multisampled) {
  gfx::fh_texlog("gpu-render", "screen", width, height);
  const wgpu::Extent3D size{
      .width = width,
      .height = height,
      .depthOrArrayLayers = 1,
  };
  const auto format = g_graphicsConfig.surfaceConfiguration.format;
  uint32_t sampleCount = 1;
  if (multisampled) {
    sampleCount = g_graphicsConfig.msaaSamples;
  }
  if (width == 0 || height == 0) {
    Log.fatal("Invalid render texture size! {}x{}, multisampled {}, format {}", width, height,
              static_cast<uint32_t>(format), multisampled);
  }
  const wgpu::TextureDescriptor textureDescriptor{
      .label = "Render texture",
      .usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopySrc |
               wgpu::TextureUsage::CopyDst,
      .dimension = wgpu::TextureDimension::e2D,
      .size = size,
      .format = format,
      .mipLevelCount = 1,
      .sampleCount = sampleCount,
  };
  auto texture = g_device.CreateTexture(&textureDescriptor);

  constexpr wgpu::TextureViewDescriptor viewDescriptor{
      .label = "Render texture view",
      .dimension = wgpu::TextureViewDimension::e2D,
  };
  auto view = texture.CreateView(&viewDescriptor);

  constexpr wgpu::SamplerDescriptor samplerDescriptor{
      .label = "Render sampler",
      .addressModeU = wgpu::AddressMode::ClampToEdge,
      .addressModeV = wgpu::AddressMode::ClampToEdge,
      .addressModeW = wgpu::AddressMode::ClampToEdge,
      .magFilter = wgpu::FilterMode::Linear,
      .minFilter = wgpu::FilterMode::Linear,
      .mipmapFilter = wgpu::MipmapFilterMode::Linear,
      .lodMinClamp = 0.f,
      .lodMaxClamp = 1000.f,
      .maxAnisotropy = 1,
  };
  auto sampler = g_device.CreateSampler(&samplerDescriptor);

  return {
      .texture = std::move(texture),
      .view = std::move(view),
      .size = size,
      .format = format,
      .sampler = std::move(sampler),
  };
}

const TextureWithSampler& present_source() noexcept {
  return g_graphicsConfig.msaaSamples > 1 ? g_frameBufferResolved : g_frameBuffer;
}

void set_resampler(AuroraSampler sampler) noexcept {
  switch (sampler) {
  case SAMPLER_AREA:
  case SAMPLER_BILINEAR:
    g_Resampler = sampler;
    return;
  default:
    g_Resampler = SAMPLER_BILINEAR;
    return;
  }
}

AuroraSampler get_resampler() noexcept { return g_Resampler; }

Viewport calculate_present_viewport(uint32_t surface_width, uint32_t surface_height, uint32_t content_width, uint32_t content_height) noexcept {
  if (const char* fhSt = std::getenv("FOXHOLLOW_SCREEN_STYLE"); fhSt && std::strcmp(fhSt, "narrow") == 0) { content_width = 4; content_height = 3; }
  if (surface_width == 0 || surface_height == 0 || content_width == 0 || content_height == 0) {
    return {};
  }

  uint32_t viewport_width = surface_width;
  uint32_t viewport_height = std::min<uint32_t>(
      surface_height, std::max<uint32_t>(1u, static_cast<uint32_t>(std::lround(static_cast<double>(viewport_width) *
                                                                               static_cast<double>(content_height) /
                                                                               static_cast<double>(content_width)))));
  if (viewport_height == surface_height) {
    viewport_width = std::min<uint32_t>(
        surface_width, std::max<uint32_t>(1u, static_cast<uint32_t>(std::lround(static_cast<double>(viewport_height) *
                                                                                static_cast<double>(content_width) /
                                                                                static_cast<double>(content_height)))));
  }

  return {
      .left = static_cast<float>((surface_width - viewport_width) / 2),
      .top = static_cast<float>((surface_height - viewport_height) / 2),
      .width = static_cast<float>(viewport_width),
      .height = static_cast<float>(viewport_height),
      .znear = 0.f,
      .zfar = 1.f,
  };
}

static TextureWithSampler create_depth_texture(uint32_t width, uint32_t height) {
  gfx::fh_texlog("gpu-depth", "screen", width, height);
  const wgpu::Extent3D size{
      .width = width,
      .height = height,
      .depthOrArrayLayers = 1,
  };
  const auto format = g_graphicsConfig.depthFormat;
  const wgpu::TextureDescriptor textureDescriptor{
      .label = "Depth texture",
      .usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding,
      .dimension = wgpu::TextureDimension::e2D,
      .size = size,
      .format = format,
      .mipLevelCount = 1,
      .sampleCount = g_graphicsConfig.msaaSamples,
  };
  auto texture = g_device.CreateTexture(&textureDescriptor);

  const wgpu::TextureViewDescriptor viewDescriptor{
      .label = "Depth texture view",
      .dimension = wgpu::TextureViewDimension::e2D,
  };
  auto view = texture.CreateView(&viewDescriptor);

  const wgpu::SamplerDescriptor samplerDescriptor{
      .label = "Depth sampler",
      .addressModeU = wgpu::AddressMode::ClampToEdge,
      .addressModeV = wgpu::AddressMode::ClampToEdge,
      .addressModeW = wgpu::AddressMode::ClampToEdge,
      .magFilter = wgpu::FilterMode::Linear,
      .minFilter = wgpu::FilterMode::Linear,
      .mipmapFilter = wgpu::MipmapFilterMode::Linear,
      .lodMinClamp = 0.f,
      .lodMaxClamp = 1000.f,
      .maxAnisotropy = 1,
  };
  auto sampler = g_device.CreateSampler(&samplerDescriptor);

  return {
      .texture = std::move(texture),
      .view = std::move(view),
      .size = size,
      .format = format,
      .sampler = std::move(sampler),
  };
}

static TextureWithSampler create_normal_texture(uint32_t width, uint32_t height) {
  gfx::fh_texlog("gpu-normal", "screen", width, height);
  const wgpu::Extent3D size{width, height, 1};
  const wgpu::TextureDescriptor desc{
      .label = "Scene normals",
      .usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc,
      .size = size,
      .format = NormalBufferFormat,
  };
  auto texture = g_device.CreateTexture(&desc);
  auto view = texture.CreateView();
  return {.texture = std::move(texture), .view = std::move(view), .size = size, .format = NormalBufferFormat};
}

bool enable_normal_buffer() {
  if (g_graphicsConfig.normalBuffer) {
    return true;
  }
  if (!g_hasCoreFeatures || g_graphicsConfig.msaaSamples != 1 || !g_device || g_frameBuffer.size.width == 0 ||
      g_frameBuffer.size.height == 0) {
    return false;
  }
  g_normalBuffer = create_normal_texture(g_frameBuffer.size.width, g_frameBuffer.size.height);
  g_graphicsConfig.normalBuffer = true;
  return true;
}

void create_copy_pipeline() {
  wgpu::ShaderSourceWGSL sourceDescriptor{};
  sourceDescriptor.code = R"""(
@group(0) @binding(0)
var efb_sampler: sampler;
@group(0) @binding(1)
var efb_texture: texture_2d<f32>;

struct VertexOutput {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

var<private> pos: array<vec2<f32>, 3> = array<vec2<f32>, 3>(
    vec2(-1.0, 1.0),
    vec2(-1.0, -3.0),
    vec2(3.0, 1.0),
);
var<private> uvs: array<vec2<f32>, 3> = array<vec2<f32>, 3>(
    vec2(0.0, 0.0),
    vec2(0.0, 2.0),
    vec2(2.0, 0.0),
);

@vertex
fn vs_main(@builtin(vertex_index) vtxIdx: u32) -> VertexOutput {
    var out: VertexOutput;
    out.pos = vec4<f32>(pos[vtxIdx], 0.0, 1.0);
    out.uv = uvs[vtxIdx];
    return out;
}

@fragment
fn fs_opaque(in: VertexOutput) -> @location(0) vec4<f32> {
    let color = textureSample(efb_texture, efb_sampler, in.uv);
    return vec4(color.rgb, 1.0);
}

@fragment
fn fs_premultiplied_alpha(in: VertexOutput) -> @location(0) vec4<f32> {
    return textureSample(efb_texture, efb_sampler, in.uv);
}
)""";
  const wgpu::ShaderModuleDescriptor moduleDescriptor{
      .nextInChain = &sourceDescriptor,
      .label = "XFB Copy Module",
  };
  auto module = g_device.CreateShaderModule(&moduleDescriptor);
  const std::array bindGroupLayoutEntries{
      wgpu::BindGroupLayoutEntry{
          .binding = 0,
          .visibility = wgpu::ShaderStage::Fragment,
          .sampler =
              wgpu::SamplerBindingLayout{
                  .type = wgpu::SamplerBindingType::Filtering,
              },
      },
      wgpu::BindGroupLayoutEntry{
          .binding = 1,
          .visibility = wgpu::ShaderStage::Fragment,
          .texture =
              wgpu::TextureBindingLayout{
                  .sampleType = wgpu::TextureSampleType::Float,
                  .viewDimension = wgpu::TextureViewDimension::e2D,
              },
      },
  };
  const wgpu::BindGroupLayoutDescriptor bindGroupLayoutDescriptor{
      .entryCount = bindGroupLayoutEntries.size(),
      .entries = bindGroupLayoutEntries.data(),
  };
  g_CopyBindGroupLayout = g_device.CreateBindGroupLayout(&bindGroupLayoutDescriptor);
  const wgpu::PipelineLayoutDescriptor layoutDescriptor{
      .bindGroupLayoutCount = 1,
      .bindGroupLayouts = &g_CopyBindGroupLayout,
  };
  auto pipelineLayout = g_device.CreatePipelineLayout(&layoutDescriptor);

  const auto make_copy_pipeline = [&](const char* label, const char* fragmentEntryPoint,
                                      const wgpu::BlendState* blend) {
    const std::array colorTargets{wgpu::ColorTargetState{
        .format = g_graphicsConfig.surfaceConfiguration.format,
        .blend = blend,
        .writeMask = wgpu::ColorWriteMask::All,
    }};
    const wgpu::FragmentState fragmentState{
        .module = module,
        .entryPoint = fragmentEntryPoint,
        .targetCount = colorTargets.size(),
        .targets = colorTargets.data(),
    };
    const wgpu::RenderPipelineDescriptor pipelineDescriptor{
        .label = label,
        .layout = pipelineLayout,
        .vertex =
            wgpu::VertexState{
                .module = module,
                .entryPoint = "vs_main",
            },
        .primitive =
            wgpu::PrimitiveState{
                .topology = wgpu::PrimitiveTopology::TriangleList,
            },
        .multisample =
            wgpu::MultisampleState{
                .count = 1,
                .mask = UINT32_MAX,
            },
        .fragment = &fragmentState,
    };
    return g_device.CreateRenderPipeline(&pipelineDescriptor);
  };
  g_CopyPipeline = make_copy_pipeline("XFB Copy Pipeline", "fs_opaque", nullptr);

  const wgpu::BlendState premultipliedAlphaBlend{
      .color =
          {
              .operation = wgpu::BlendOperation::Add,
              .srcFactor = wgpu::BlendFactor::One,
              .dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha,
          },
      .alpha =
          {
              .operation = wgpu::BlendOperation::Add,
              .srcFactor = wgpu::BlendFactor::One,
              .dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha,
          },
  };
  g_CopyPremultipliedAlphaPipeline =
      make_copy_pipeline("XFB Premultiplied Alpha Copy Pipeline", "fs_premultiplied_alpha", &premultipliedAlphaBlend);
}

void create_resample_pipeline() {
  wgpu::ShaderSourceWGSL sourceDescriptor{};
  sourceDescriptor.code = resampleShaderSource;
  const wgpu::ShaderModuleDescriptor moduleDescriptor{
      .nextInChain = &sourceDescriptor,
      .label = "Present Resample Module",
  };
  auto module = g_device.CreateShaderModule(&moduleDescriptor);
  const std::array colorTargets{wgpu::ColorTargetState{
      .format = g_graphicsConfig.surfaceConfiguration.format,
      .writeMask = wgpu::ColorWriteMask::All,
  }};
  const wgpu::FragmentState fragmentState{
      .module = module,
      .entryPoint = "fs_main",
      .targetCount = colorTargets.size(),
      .targets = colorTargets.data(),
  };
  const std::array bindGroupLayoutEntries{
      wgpu::BindGroupLayoutEntry{
          .binding = 0,
          .visibility = wgpu::ShaderStage::Fragment,
          .buffer =
              wgpu::BufferBindingLayout{
                  .type = wgpu::BufferBindingType::Uniform,
              },
      },
      wgpu::BindGroupLayoutEntry{
          .binding = 1,
          .visibility = wgpu::ShaderStage::Fragment,
          .sampler =
              wgpu::SamplerBindingLayout{
                  .type = wgpu::SamplerBindingType::Filtering,
              },
      },
      wgpu::BindGroupLayoutEntry{
          .binding = 2,
          .visibility = wgpu::ShaderStage::Fragment,
          .texture =
              wgpu::TextureBindingLayout{
                  .sampleType = wgpu::TextureSampleType::Float,
                  .viewDimension = wgpu::TextureViewDimension::e2D,
              },
      },
  };
  const wgpu::BindGroupLayoutDescriptor bindGroupLayoutDescriptor{
      .entryCount = bindGroupLayoutEntries.size(),
      .entries = bindGroupLayoutEntries.data(),
  };
  g_ResampleBindGroupLayout = g_device.CreateBindGroupLayout(&bindGroupLayoutDescriptor);
  const wgpu::PipelineLayoutDescriptor layoutDescriptor{
      .bindGroupLayoutCount = 1,
      .bindGroupLayouts = &g_ResampleBindGroupLayout,
  };
  auto pipelineLayout = g_device.CreatePipelineLayout(&layoutDescriptor);
  const wgpu::RenderPipelineDescriptor pipelineDescriptor{
      .label = "Present Resample Pipeline",
      .layout = pipelineLayout,
      .vertex =
          wgpu::VertexState{
              .module = module,
              .entryPoint = "vs_main",
          },
      .primitive =
          wgpu::PrimitiveState{
              .topology = wgpu::PrimitiveTopology::TriangleList,
          },
      .multisample =
          wgpu::MultisampleState{
              .count = 1,
              .mask = UINT32_MAX,
          },
      .fragment = &fragmentState,
  };
  g_ResamplePipeline = g_device.CreateRenderPipeline(&pipelineDescriptor);
  {
    // FSR 1 upscaler passes (used only when FOXHOLLOW_UPSCALER=fsr and the frame is upscaled).
    auto fsrFragment = fragmentState;
    auto fsrDescriptor = pipelineDescriptor;
    fsrDescriptor.fragment = &fsrFragment;
    fsrFragment.entryPoint = "fs_sgsr";
    fsrDescriptor.label = "Present SGSR Pipeline";
    g_ResampleEasuPipeline = g_device.CreateRenderPipeline(&fsrDescriptor);
    fsrFragment.entryPoint = "fs_rcas";
    fsrDescriptor.label = "Present FSR RCAS Pipeline";
    g_ResampleRcasPipeline = g_device.CreateRenderPipeline(&fsrDescriptor);
  }

  const wgpu::BufferDescriptor uniformBufferDescriptor{
      .label = "Present Resample Uniform Buffer",
      .usage = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::Uniform,
      .size = AURORA_ALIGN(sizeof(ResampleUniformBlock), 16),
  };
  g_ResampleUniformBuffer = g_device.CreateBuffer(&uniformBufferDescriptor);
  g_ResampleUniformBuffer2 = g_device.CreateBuffer(&uniformBufferDescriptor);
}

wgpu::BindGroup create_copy_bind_group(const TextureWithSampler& source) {
  const std::array bindGroupEntries{
      wgpu::BindGroupEntry{
          .binding = 0,
          .sampler = source.sampler,
      },
      wgpu::BindGroupEntry{
          .binding = 1,
          .textureView = source.view,
      },
  };
  const wgpu::BindGroupDescriptor bindGroupDescriptor{
      .layout = g_CopyBindGroupLayout,
      .entryCount = bindGroupEntries.size(),
      .entries = bindGroupEntries.data(),
  };
  return g_device.CreateBindGroup(&bindGroupDescriptor);
}

// --- Screen filter slots -------------------------------------------------------------------------------------------
// Filters that read neighbouring pixels of the picture. As Filter 2 they must read Filter 1's finished picture, which
// takes a pass of its own; the colour looks just take the colour they are handed and stack in one pass.
static bool fh_filter_structural(int id) {
  return id == 10 || id == 11 || id == 14 || id == 15 || id == 16 || id == 17 || id == 18 || id == 20;
}
// Each slot is id * 32 + strength / 5. `twoPass` is set when Filter 2 needs Filter 1 drawn first.
static void fh_filter_slots(int& slot1, int& slot2, bool& twoPass) {
  const int photo = g_fhPhotoFilter.load(std::memory_order_relaxed);
  const int id1 = photo >= 0 ? photo : g_fhGameFilter.load(std::memory_order_relaxed);
  slot1 = id1 * 32 + g_fhFilterStrength.load(std::memory_order_relaxed) / 5;
  slot2 = g_fhFilter2.load(std::memory_order_relaxed);
  if (slot2 / 32 == id1) {
    slot2 = 0;  // never the same filter twice
  }
  if (id1 == 0) {
    slot1 = slot2;  // a lone Filter 2 is just one filter
    slot2 = 0;
  }
  twoPass = slot2 != 0 && fh_filter_structural(slot2 / 32);
}
static bool g_fhPrepassDone = false;

// When Filter 2 needs it: draws the upscaled frame with Filter 1 into a screen-sized texture, before the swapchain
// pass begins. resample_present_into then draws that texture with Filter 2. Costs nothing in every other case.
bool fh_filter_prepass(const wgpu::CommandEncoder& encoder, const Viewport& viewport) {
  g_fhPrepassDone = false;
  int slot1 = 0, slot2 = 0;
  bool twoPass = false;
  fh_filter_slots(slot1, slot2, twoPass);
  const auto& source = present_source();
  const uint32_t width = viewport_extent(viewport.width);
  const uint32_t height = viewport_extent(viewport.height);
  if (!twoPass || !g_ResamplePipeline || !source.view || width == 0 || height == 0) {
    return false;
  }
  if (!g_resampledFrameBuffer.view || g_resampledFrameBuffer.size.width != width ||
      g_resampledFrameBuffer.size.height != height || g_resampledFrameBuffer.format != source.format) {
    g_resampledFrameBuffer = create_render_texture(width, height, false);
  }
  const bool useSgsr = fh_fsr_enabled() && g_ResampleEasuPipeline && source.size.width < width && source.size.height < height;
  ResampleUniformBlock uniform{
      .samplerMode = sampler_mode(g_Resampler),
      .frameWidth = static_cast<float>(width),
      .frameHeight = static_cast<float>(height),
  };
  uniform.pad[0] = static_cast<float>(g_fhFsr.load(std::memory_order_relaxed));
  uniform.pad[1] = static_cast<float>(slot1);
  if (useSgsr) {
    const float inW = static_cast<float>(source.size.width);
    const float inH = static_cast<float>(source.size.height);
    uniform.easuCon[0] = 1.f / inW;
    uniform.easuCon[1] = 1.f / inH;
    uniform.easuCon[2] = inW;
    uniform.easuCon[3] = inH;
    uniform.rcasSharpness = 2.0f;
  }
  g_queue.WriteBuffer(g_ResampleUniformBuffer, 0, &uniform, sizeof(uniform));
  const std::array bindGroupEntries{
      wgpu::BindGroupEntry{
          .binding = 0,
          .buffer = g_ResampleUniformBuffer,
          .size = AURORA_ALIGN(sizeof(ResampleUniformBlock), 16),
      },
      wgpu::BindGroupEntry{
          .binding = 1,
          .sampler = source.sampler,
      },
      wgpu::BindGroupEntry{
          .binding = 2,
          .textureView = source.view,
      },
  };
  const wgpu::BindGroupDescriptor bindGroupDescriptor{
      .layout = g_ResampleBindGroupLayout,
      .entryCount = bindGroupEntries.size(),
      .entries = bindGroupEntries.data(),
  };
  const std::array attachments{
      wgpu::RenderPassColorAttachment{
          .view = g_resampledFrameBuffer.view,
          .loadOp = wgpu::LoadOp::Clear,
          .storeOp = wgpu::StoreOp::Store,
      },
  };
  const wgpu::RenderPassDescriptor renderPassDescriptor{
      .label = "Screen filter 1 pass",
      .colorAttachmentCount = attachments.size(),
      .colorAttachments = attachments.data(),
  };
  const auto pass = encoder.BeginRenderPass(&renderPassDescriptor);
  pass.SetPipeline(useSgsr ? g_ResampleEasuPipeline : g_ResamplePipeline);
  pass.SetBindGroup(0, g_device.CreateBindGroup(&bindGroupDescriptor), 0, nullptr);
  pass.SetViewport(0.f, 0.f, static_cast<float>(width), static_cast<float>(height), 0.f, 1.f);
  pass.Draw(3);
  pass.End();
  g_fhPrepassDone = true;
  return true;
}

// Draws the resampled (or SGSR-upscaled) frame straight into an already-begun swapchain pass whose viewport is the
// present viewport. Saves a full-screen write + read every frame versus resample_present_source + copy.
bool resample_present_into(const wgpu::RenderPassEncoder& pass, const Viewport& viewport) {
  const auto& source = present_source();
  const uint32_t width = viewport_extent(viewport.width);
  const uint32_t height = viewport_extent(viewport.height);
  if (!g_ResamplePipeline || !source.view || width == 0 || height == 0) {
    return false;
  }
  int slot1 = 0, slot2 = 0;
  bool twoPass = false;
  fh_filter_slots(slot1, slot2, twoPass);
  if (g_fhPrepassDone && g_resampledFrameBuffer.view) {
    // Filter 1 is already drawn at screen size: show that picture through Filter 2. Its own uniform buffer, because
    // both passes are recorded before either runs.
    g_fhPrepassDone = false;
    ResampleUniformBlock second{
        .frameWidth = static_cast<float>(width),
        .frameHeight = static_cast<float>(height),
    };
    second.pad[1] = static_cast<float>(slot2);
    second.origin[0] = std::floor(viewport.left);
    second.origin[1] = std::floor(viewport.top);
    g_queue.WriteBuffer(g_ResampleUniformBuffer2, 0, &second, sizeof(second));
    const std::array secondEntries{
        wgpu::BindGroupEntry{
            .binding = 0,
            .buffer = g_ResampleUniformBuffer2,
            .size = AURORA_ALIGN(sizeof(ResampleUniformBlock), 16),
        },
        wgpu::BindGroupEntry{
            .binding = 1,
            .sampler = g_resampledFrameBuffer.sampler,
        },
        wgpu::BindGroupEntry{
            .binding = 2,
            .textureView = g_resampledFrameBuffer.view,
        },
    };
    const wgpu::BindGroupDescriptor secondDescriptor{
        .layout = g_ResampleBindGroupLayout,
        .entryCount = secondEntries.size(),
        .entries = secondEntries.data(),
    };
    pass.SetPipeline(g_ResamplePipeline);
    pass.SetBindGroup(0, g_device.CreateBindGroup(&secondDescriptor), 0, nullptr);
    pass.Draw(3);
    return true;
  }
  const bool useSgsr = fh_fsr_enabled() && g_ResampleEasuPipeline && source.size.width < width && source.size.height < height;
  ResampleUniformBlock uniform{
      .samplerMode = sampler_mode(g_Resampler),
      .frameWidth = static_cast<float>(width),
      .frameHeight = static_cast<float>(height),
  };
  uniform.pad[0] = static_cast<float>(g_fhFsr.load(std::memory_order_relaxed));
  // 10 bits per slot (20 bits, exact in a float). If the pass for Filter 2 could not run, Filter 1 alone is shown.
  uniform.pad[1] = static_cast<float>((twoPass ? 0 : slot2) * 1024 + slot1);
  uniform.origin[0] = std::floor(viewport.left);
  uniform.origin[1] = std::floor(viewport.top);
  if (useSgsr) {
    const float inW = static_cast<float>(source.size.width);
    const float inH = static_cast<float>(source.size.height);
    uniform.easuCon[0] = 1.f / inW;
    uniform.easuCon[1] = 1.f / inH;
    uniform.easuCon[2] = inW;
    uniform.easuCon[3] = inH;
    uniform.rcasSharpness = 2.0f;
  }
  g_queue.WriteBuffer(g_ResampleUniformBuffer, 0, &uniform, sizeof(uniform));
  const std::array bindGroupEntries{
      wgpu::BindGroupEntry{
          .binding = 0,
          .buffer = g_ResampleUniformBuffer,
          .size = AURORA_ALIGN(sizeof(ResampleUniformBlock), 16),
      },
      wgpu::BindGroupEntry{
          .binding = 1,
          .sampler = source.sampler,
      },
      wgpu::BindGroupEntry{
          .binding = 2,
          .textureView = source.view,
      },
  };
  const wgpu::BindGroupDescriptor bindGroupDescriptor{
      .layout = g_ResampleBindGroupLayout,
      .entryCount = bindGroupEntries.size(),
      .entries = bindGroupEntries.data(),
  };
  pass.SetPipeline(useSgsr ? g_ResampleEasuPipeline : g_ResamplePipeline);
  pass.SetBindGroup(0, g_device.CreateBindGroup(&bindGroupDescriptor), 0, nullptr);
  pass.Draw(3);
  return true;
}

const TextureWithSampler& resample_present_source(const wgpu::CommandEncoder& encoder, const Viewport& viewport) {
  const auto& source = present_source();
  const uint32_t width = viewport_extent(viewport.width);
  const uint32_t height = viewport_extent(viewport.height);
  if (!g_resampledFrameBuffer.view || g_resampledFrameBuffer.size.width != width ||
      g_resampledFrameBuffer.size.height != height || g_resampledFrameBuffer.format != source.format) {
    g_resampledFrameBuffer = create_render_texture(width, height, false);
  }

  const bool fsrEnabled = fh_fsr_enabled();
  // FSR only helps when the frame is being enlarged; downscaling keeps the normal path.
  const bool useFsr = fsrEnabled && g_ResampleEasuPipeline && source.size.width < width && source.size.height < height;
  ResampleUniformBlock uniform{
      .samplerMode = sampler_mode(g_Resampler),
      .frameWidth = static_cast<float>(width),
      .frameHeight = static_cast<float>(height),
  };
  if (useFsr) {
    const float inW = static_cast<float>(source.size.width);
    const float inH = static_cast<float>(source.size.height);
    const float outW = static_cast<float>(width);
    const float outH = static_cast<float>(height);
    const float con[16] = {inW / outW, inH / outH, 0.5f * inW / outW - 0.5f, 0.5f * inH / outH - 0.5f,
                           1.f / inW,  1.f / inH,  1.f / inW,                 -1.f / inH,
                           -1.f / inW, 2.f / inH,  1.f / inW,                 2.f / inH,
                           0.f,        4.f / inH,  0.f,                       0.f};
    std::memcpy(uniform.easuCon, con, sizeof(con));
    // Single-pass SGSR: con0 = (1/inW, 1/inH, inW, inH); rcasSharpness carries the edge sharpness (SGSR default 2).
    uniform.easuCon[0] = 1.f / inW;
    uniform.easuCon[1] = 1.f / inH;
    uniform.easuCon[2] = inW;
    uniform.easuCon[3] = inH;
    uniform.rcasSharpness = 2.0f;
  }
  AURORA_ASSERT(gfx::render_worker::is_worker_thread(), "Present resample queue write must run on the render worker");
  g_queue.WriteBuffer(g_ResampleUniformBuffer, 0, &uniform, sizeof(uniform));

  const std::array bindGroupEntries{
      wgpu::BindGroupEntry{
          .binding = 0,
          .buffer = g_ResampleUniformBuffer,
          .size = AURORA_ALIGN(sizeof(ResampleUniformBlock), 16),
      },
      wgpu::BindGroupEntry{
          .binding = 1,
          .sampler = source.sampler,
      },
      wgpu::BindGroupEntry{
          .binding = 2,
          .textureView = source.view,
      },
  };
  const wgpu::BindGroupDescriptor bindGroupDescriptor{
      .layout = g_ResampleBindGroupLayout,
      .entryCount = bindGroupEntries.size(),
      .entries = bindGroupEntries.data(),
  };
  const auto bindGroup = g_device.CreateBindGroup(&bindGroupDescriptor);
  if (useFsr) {
    const auto run = [&](const wgpu::RenderPipeline& pipeline, const wgpu::BindGroup& group,
                         const wgpu::TextureView& target, const char* label) {
      const std::array fsrAttachments{
          wgpu::RenderPassColorAttachment{
              .view = target,
              .loadOp = wgpu::LoadOp::Undefined,
              .storeOp = wgpu::StoreOp::Store,
          },
      };
      const wgpu::RenderPassDescriptor fsrPassDescriptor{
          .label = label,
          .colorAttachmentCount = fsrAttachments.size(),
          .colorAttachments = fsrAttachments.data(),
      };
      const auto fsrPass = encoder.BeginRenderPass(&fsrPassDescriptor);
      fsrPass.SetPipeline(pipeline);
      fsrPass.SetBindGroup(0, group, 0, nullptr);
      fsrPass.SetViewport(0.f, 0.f, static_cast<float>(width), static_cast<float>(height), 0.f, 1.f);
      fsrPass.Draw(3);
      fsrPass.End();
    };
    run(g_ResampleEasuPipeline, bindGroup, g_resampledFrameBuffer.view, "SGSR upscale pass");
    return g_resampledFrameBuffer;
#if 0  // old two-pass FSR 1 (EASU -> RCAS); kept for reference
    const std::array rcasEntries{
        wgpu::BindGroupEntry{
            .binding = 0,
            .buffer = g_ResampleUniformBuffer,
            .size = AURORA_ALIGN(sizeof(ResampleUniformBlock), 16),
        },
        wgpu::BindGroupEntry{
            .binding = 1,
            .sampler = g_fsrEasuBuffer.sampler,
        },
        wgpu::BindGroupEntry{
            .binding = 2,
            .textureView = g_fsrEasuBuffer.view,
        },
    };
    const wgpu::BindGroupDescriptor rcasGroupDescriptor{
        .layout = g_ResampleBindGroupLayout,
        .entryCount = rcasEntries.size(),
        .entries = rcasEntries.data(),
    };
    run(g_ResampleRcasPipeline, g_device.CreateBindGroup(&rcasGroupDescriptor), g_resampledFrameBuffer.view,
        "FSR RCAS pass");
    return g_resampledFrameBuffer;
#endif
  }

  const std::array attachments{
      wgpu::RenderPassColorAttachment{
          .view = g_resampledFrameBuffer.view,
          .loadOp = wgpu::LoadOp::Undefined,
          .storeOp = wgpu::StoreOp::Store,
      },
  };
  const wgpu::RenderPassDescriptor renderPassDescriptor{
      .label = "Present resample render pass",
      .colorAttachmentCount = attachments.size(),
      .colorAttachments = attachments.data(),
      .timestampWrites = gpu_prof::pass_writes("Present resample"),
  };
  const auto pass = encoder.BeginRenderPass(&renderPassDescriptor);
  pass.SetPipeline(g_ResamplePipeline);
  pass.SetBindGroup(0, bindGroup, 0, nullptr);
  pass.SetViewport(0.f, 0.f, static_cast<float>(width), static_cast<float>(height), 0.f, 1.f);
  pass.Draw(3);
  pass.End();

  return g_resampledFrameBuffer;
}

static wgpu::BackendType to_wgpu_backend(AuroraBackend backend) {
  switch (backend) {
  case BACKEND_WEBGPU:
    return wgpu::BackendType::WebGPU;
  case BACKEND_D3D11:
    return wgpu::BackendType::D3D11;
  case BACKEND_D3D12:
    return wgpu::BackendType::D3D12;
  case BACKEND_METAL:
    return wgpu::BackendType::Metal;
  case BACKEND_VULKAN:
    return wgpu::BackendType::Vulkan;
  case BACKEND_OPENGL:
    return wgpu::BackendType::OpenGL;
  case BACKEND_OPENGLES:
    return wgpu::BackendType::OpenGLES;
  default:
    return wgpu::BackendType::Null;
  }
}

static void release_surface_locked() noexcept { g_surface = {}; }

static bool create_surface() {
  SDL_Window* window = window::get_sdl_window();
  if (window == nullptr) {
    Log.error("Failed to create surface: no window");
    return false;
  }
  window::SurfaceLock surfaceLock;
  release_surface_locked();
  g_surface = create_window_surface(g_instance, window, "Surface");
  if (!g_surface) {
    Log.error("Failed to create surface");
    return false;
  }
  return true;
}

bool initialize(AuroraBackend auroraBackend, bool allowCpu) {
  if (!g_instance) {
    Log.info("Creating WebGPU instance");
    const std::array requiredInstanceFeatures{
        wgpu::InstanceFeatureName::TimedWaitAny,
    };
    wgpu::InstanceDescriptor instanceDescriptor{
        .requiredFeatureCount = requiredInstanceFeatures.size(),
        .requiredFeatures = requiredInstanceFeatures.data(),
    };
#ifdef WEBGPU_DAWN
    constexpr std::array instanceToggles{
        "allow_unsafe_apis",
    };
    wgpu::DawnTogglesDescriptor instanceTogglesDescriptor{wgpu::DawnTogglesDescriptor::Init{
        .enabledToggleCount = instanceToggles.size(),
        .enabledToggles = instanceToggles.data(),
    }};
    dawn::native::DawnInstanceDescriptor dawnInstanceDescriptor{};
    dawnInstanceDescriptor.nextInChain = &instanceTogglesDescriptor;
    dawnInstanceDescriptor.backendValidationLevel = dawn::native::BackendValidationLevel::Disabled;
    dawnInstanceDescriptor.SetLoggingCallback(wgpu_log);
#if _WIN32
    static const std::string systemSearchPath = [] {
      const char* systemRoot = std::getenv("SystemRoot");
      return std::string{systemRoot != nullptr && systemRoot[0] != '\0' ? systemRoot : "C:\\Windows"} +
             "\\System32\\";
    }();
    static const char* const runtimeSearchPaths[] = {systemSearchPath.c_str()};
    dawnInstanceDescriptor.additionalRuntimeSearchPathsCount = 1;
    dawnInstanceDescriptor.additionalRuntimeSearchPaths = runtimeSearchPaths;
#endif
#ifdef TRACY_ENABLE
    dawnInstanceDescriptor.platform = tracy_dawn_platform();
#endif
    instanceDescriptor.nextInChain = &dawnInstanceDescriptor;
#endif
    g_instance = wgpu::CreateInstance(&instanceDescriptor);
    if (!g_instance) {
      Log.error("Failed to create WebGPU instance");
      return false;
    }
  }
  const wgpu::BackendType backend = to_wgpu_backend(auroraBackend);
  Log.info("Attempting to initialize {}", magic_enum::enum_name(backend));
#if 0
  // D3D12's debug layer is very slow
  g_dawnInstance->EnableBackendValidation(backend != WGPUBackendType::D3D12);
#endif

  if (!create_surface()) {
    return false;
  }
  {
    const wgpu::RequestAdapterOptions options{
        .featureLevel = wgpu::FeatureLevel::Compatibility,
        .powerPreference = wgpu::PowerPreference::HighPerformance,
        .backendType = backend,
        .compatibleSurface = g_surface,
    };
    Log.info("Requesting adapter\n  Feature level: {}\n  Power preference: {}\n  Backend: {}\n  Compatible surface: {}",
             magic_enum::enum_name(options.featureLevel), magic_enum::enum_name(options.powerPreference),
             magic_enum::enum_name(options.backendType), static_cast<bool>(options.compatibleSurface));
    bool requestAdapterCallbackCompleted = false;
    wgpu::RequestAdapterStatus requestAdapterStatus = wgpu::RequestAdapterStatus::CallbackCancelled;
    std::string requestAdapterMessage;
    const auto future = g_instance.RequestAdapter(
        &options, wgpu::CallbackMode::WaitAnyOnly,
        [&](wgpu::RequestAdapterStatus status, wgpu::Adapter adapter, wgpu::StringView message) {
          requestAdapterCallbackCompleted = true;
          requestAdapterStatus = status;
          requestAdapterMessage = std::string{std::string_view{message}};
          if (status == wgpu::RequestAdapterStatus::Success) {
            g_adapter = std::move(adapter);
          } else {
            Log.warn("Adapter request failed: {}: {}", magic_enum::enum_name(status), message);
          }
        });
    const auto status = g_instance.WaitAny(future, 5000000000);
    if (status != wgpu::WaitStatus::Success) {
      if (requestAdapterCallbackCompleted) {
        Log.error("Failed to create adapter: wait status {}, request status {}, message: {}",
                  magic_enum::enum_name(status), magic_enum::enum_name(requestAdapterStatus), requestAdapterMessage);
      } else {
        Log.error("Failed to create adapter: wait status {}, request callback did not complete",
                  magic_enum::enum_name(status));
      }
      return false;
    }
    if (!g_adapter) {
      if (requestAdapterCallbackCompleted) {
        Log.error("Failed to create adapter: request status {}, message: {}",
                  magic_enum::enum_name(requestAdapterStatus), requestAdapterMessage);
      } else {
        Log.error("Failed to create adapter: request callback did not complete");
      }
      return false;
    }
  }
  g_adapter.GetInfo(&g_adapterInfo);
  auto adapterName = g_adapterInfo.device;
  if (adapterName.IsUndefined()) {
    adapterName = wgpu::StringView("Unknown");
  }
  if (!allowCpu && g_adapterInfo.adapterType == wgpu::AdapterType::CPU && backend != wgpu::BackendType::Null) {
    Log.warn("Ignoring CPU adapter: {}", adapterName);
    g_adapterInfo = {};
    g_adapter = {};
    return false;
  }
  auto description = g_adapterInfo.description;
  if (description.IsUndefined()) {
    description = wgpu::StringView("Unknown");
  }
  g_backendType = g_adapterInfo.backendType;
  const auto backendName = magic_enum::enum_name(g_backendType);
  Log.info("Graphics adapter information\n  API: {}\n  Device: {} ({})\n  Driver: {}", backendName, adapterName,
           magic_enum::enum_name(g_adapterInfo.adapterType), description);

  {
    wgpu::Limits supportedLimits{};
    g_adapter.GetLimits(&supportedLimits);
    wgpu::CompatibilityModeLimits compatibilityModeLimits{wgpu::CompatibilityModeLimits::Init{
        .maxStorageBuffersInVertexStage = 2,
        .maxStorageBuffersInFragmentStage = 2,
    }};
    const wgpu::Limits requiredLimits{
        .nextInChain = &compatibilityModeLimits,
        // Use "best" supported limits
        .maxTextureDimension1D = supportedLimits.maxTextureDimension1D == 0 ? WGPU_LIMIT_U32_UNDEFINED
                                                                            : supportedLimits.maxTextureDimension1D,
        .maxTextureDimension2D = supportedLimits.maxTextureDimension2D == 0 ? WGPU_LIMIT_U32_UNDEFINED
                                                                            : supportedLimits.maxTextureDimension2D,
        .maxTextureDimension3D = supportedLimits.maxTextureDimension3D == 0 ? WGPU_LIMIT_U32_UNDEFINED
                                                                            : supportedLimits.maxTextureDimension3D,
        .maxTextureArrayLayers = supportedLimits.maxTextureArrayLayers == 0 ? WGPU_LIMIT_U32_UNDEFINED
                                                                            : supportedLimits.maxTextureArrayLayers,
        .maxStorageBuffersPerShaderStage = 2,
        .minUniformBufferOffsetAlignment =
            supportedLimits.minUniformBufferOffsetAlignment < 64 ? 64 : supportedLimits.minUniformBufferOffsetAlignment,
        .minStorageBufferOffsetAlignment =
            supportedLimits.minStorageBufferOffsetAlignment < 16 ? 16 : supportedLimits.minStorageBufferOffsetAlignment,
        .maxImmediateSize = sizeof(gx::DrawImmediateData),
    };
    Log.info(
        "Using limits:"
        "\n  maxTextureDimension1D: {}"
        "\n  maxTextureDimension2D: {}"
        "\n  maxTextureDimension3D: {}"
        "\n  maxTextureArrayLayers: {}"
        "\n  maxStorageBuffersPerShaderStage: {}"
        "\n  minUniformBufferOffsetAlignment: {}"
        "\n  minStorageBufferOffsetAlignment: {}"
        "\n  maxImmediateSize: {}",
        requiredLimits.maxTextureDimension1D, requiredLimits.maxTextureDimension2D,
        requiredLimits.maxTextureDimension3D, requiredLimits.maxTextureArrayLayers,
        requiredLimits.maxStorageBuffersPerShaderStage, requiredLimits.minUniformBufferOffsetAlignment,
        requiredLimits.minStorageBufferOffsetAlignment, requiredLimits.maxImmediateSize);
    std::vector<wgpu::FeatureName> requiredFeatures;
    g_hasCoreFeatures = false;
    g_bcTexturesSupported = false;
    g_astcTexturesSupported = false;
    g_textureComponentSwizzleSupported = false;
    g_dualSourceBlendingSupported = false;
    g_gxClipEmulationSupported = false;
    bool depthClipControlSupported = false;
    bool clipDistancesSupported = false;
    wgpu::SupportedFeatures supportedFeatures;
    g_adapter.GetFeatures(&supportedFeatures);
    for (size_t i = 0; i < supportedFeatures.featureCount; ++i) {
      const auto feature = supportedFeatures.features[i];
      if (feature == wgpu::FeatureName::CoreFeaturesAndLimits || feature == wgpu::FeatureName::TextureCompressionBC ||
          feature == wgpu::FeatureName::TextureCompressionASTC ||
          feature == wgpu::FeatureName::TextureComponentSwizzle || feature == wgpu::FeatureName::DualSourceBlending) {
        if (feature == wgpu::FeatureName::CoreFeaturesAndLimits) {
          g_hasCoreFeatures = true;
        } else if (feature == wgpu::FeatureName::TextureCompressionBC) {
          g_bcTexturesSupported = true;
        } else if (feature == wgpu::FeatureName::TextureCompressionASTC) {
          g_astcTexturesSupported = true;
        } else if (feature == wgpu::FeatureName::TextureComponentSwizzle) {
          g_textureComponentSwizzleSupported = true;
        } else if (feature == wgpu::FeatureName::DualSourceBlending) {
          g_dualSourceBlendingSupported = true;
        }
        requiredFeatures.push_back(feature);
      }
      if (feature == wgpu::FeatureName::DepthClipControl) {
        depthClipControlSupported = true;
      } else if (feature == wgpu::FeatureName::ClipDistances) {
        clipDistancesSupported = true;
      }
#ifdef TRACY_ENABLE
      if (feature == wgpu::FeatureName::TimestampQuery) {
        requiredFeatures.push_back(feature);
      }
#endif
    }
    // Adreno 840's Vulkan driver fails to compile game shaders that write clip_distances,
    // so that GPU does the same clipping with a discard in the fragment shader.
    g_gxClipInFragment = g_backendType == wgpu::BackendType::Vulkan &&
                         std::string_view(g_adapterInfo.device).find("Adreno (TM) 84") != std::string_view::npos;
    if (depthClipControlSupported && clipDistancesSupported) {
      requiredFeatures.push_back(wgpu::FeatureName::DepthClipControl);
      requiredFeatures.push_back(wgpu::FeatureName::ClipDistances);
      g_gxClipEmulationSupported = true;
    }
    std::string featureList;
    for (auto featureName : requiredFeatures) {
      featureList += "\n  ";
      featureList += magic_enum::enum_name(featureName);
    }
    Log.info("Enabling features: {}", featureList);
#ifdef WEBGPU_DAWN
    wgpu::DawnCacheDeviceDescriptor cacheDescriptor({.nextInChain = nullptr});
    cacheDescriptor.SetDawnLoadCacheDataCallback(
        [](std::span<const std::byte> key, std::span<std::byte> value) noexcept -> size_t {
          return load_from_cache(key.data(), key.size(), value.data(), value.size(), nullptr);
        });
    cacheDescriptor.SetDawnStoreCacheDataCallback(
        [](std::span<const std::byte> key, std::span<const std::byte> value) noexcept {
          store_to_cache(key.data(), key.size(), value.data(), value.size(), nullptr);
        });

    constexpr std::array enableToggles{
#if _WIN32
        "use_dxc",
#ifndef NDEBUG
        "emit_hlsl_debug_symbols",
#endif
#endif
#ifdef NDEBUG
        "skip_validation",
        "disable_robustness",
#endif
#ifndef ANDROID
        "use_user_defined_labels_in_backend",
#endif
        "disable_symbol_renaming",
        "enable_immediate_error_handling",
        "gl_allow_context_on_multi_threads",
    };
    constexpr std::array disableToggles{
        "timestamp_quantization",
        // Adreno strikes again!
        // https://github.com/TwilitRealm/dusklight/issues/2563
        "use_spirv_reconvergence_mode",
    };
    // Adreno 840 (Snapdragon 8 Elite Gen 5: S26 Ultra, Xiaomi 17 Ultra) garbles all game text and HUD icons
    // when Dawn's bounds checks are off, so keep them on for that GPU only.
    std::vector<const char*> enabled(enableToggles.begin(), enableToggles.end());
    std::vector<const char*> disabled(disableToggles.begin(), disableToggles.end());
    if (std::string_view(g_adapterInfo.device).find("Adreno (TM) 84") != std::string_view::npos) {
      std::erase_if(enabled, [](const char* t) { return std::strcmp(t, "disable_robustness") == 0; });
      // On Vulkan the checks must also be in the shader, not left to the driver's robustness2.
      disabled.push_back("vulkan_use_buffer_robust_access_2");
    }
    wgpu::DawnTogglesDescriptor togglesDescriptor(wgpu::DawnTogglesDescriptor::Init{
        .nextInChain = &cacheDescriptor,
        .enabledToggleCount = enabled.size(),
        .enabledToggles = enabled.data(),
        .disabledToggleCount = disabled.size(),
        .disabledToggles = disabled.data(),
    });
#endif
    wgpu::DeviceDescriptor deviceDescriptor({
#ifdef WEBGPU_DAWN
        .nextInChain = &togglesDescriptor,
#endif
        .requiredFeatureCount = requiredFeatures.size(),
        .requiredFeatures = requiredFeatures.data(),
        .requiredLimits = &requiredLimits,
    });
    deviceDescriptor.SetUncapturedErrorCallback(
        [](const wgpu::Device& device, wgpu::ErrorType type, wgpu::StringView message) {
          if (g_initialized) {
#ifdef _WIN32
            // One bad draw is dropped and logged; it must not take the game down.
            Log.error("WebGPU error {}: {}", underlying(type), message);
#else
            FATAL("WebGPU error {}: {}", underlying(type), message);
#endif
          } else {
            Log.warn("WebGPU error {}: {}", underlying(type), message);
          }
        });
    deviceDescriptor.SetDeviceLostCallback(
        wgpu::CallbackMode::AllowSpontaneous,
        [](const wgpu::Device& device, wgpu::DeviceLostReason reason, wgpu::StringView message) {
          if (g_initialized) {
            FATAL("Device lost: {}", message);
          } else {
            Log.warn("Device lost: {}", message);
          }
        });
    const auto future =
        g_adapter.RequestDevice(&deviceDescriptor, wgpu::CallbackMode::WaitAnyOnly,
                                [](wgpu::RequestDeviceStatus status, wgpu::Device device, wgpu::StringView message) {
                                  if (status == wgpu::RequestDeviceStatus::Success) {
                                    g_device = std::move(device);
                                  } else {
                                    Log.warn("Device request failed: {}", message);
                                  }
                                });
    const auto status = g_instance.WaitAny(future, 5000000000);
    if (status != wgpu::WaitStatus::Success) {
      Log.error("Failed to create device: {}", magic_enum::enum_name(status));
      return false;
    }
    if (!g_device) {
      return false;
    }
    g_device.SetLoggingCallback(wgpu_log);
  }
  g_queue = g_device.GetQueue();

  const wgpu::Status status = g_surface.GetCapabilities(g_adapter, &g_surfaceCapabilities);
  if (status != wgpu::Status::Success) {
    Log.error("Failed to get surface capabilities: {}", magic_enum::enum_name(status));
    return false;
  }
  if (g_surfaceCapabilities.formatCount == 0) {
    Log.error("Surface has no formats");
    return false;
  }
  if (g_surfaceCapabilities.presentModeCount == 0) {
    Log.error("Surface has no present modes");
    return false;
  }
  auto surfaceFormat = best_surface_format();
  g_vsyncEnabled.store(g_config.vsync, std::memory_order_release);
  auto presentMode = select_present_mode(g_surfaceCapabilities);
  Log.info("Using surface format {}, present mode {}", magic_enum::enum_name(surfaceFormat),
           magic_enum::enum_name(presentMode));
  const auto size = window::get_window_size();
  g_graphicsConfig = GraphicsConfig{
      .surfaceConfiguration =
          wgpu::SurfaceConfiguration{
              .format = surfaceFormat,
#ifdef __ANDROID__
              .usage = wgpu::TextureUsage::RenderAttachment,
#else
              // CopySrc: photo mode reads the finished frame back to save it (aurora_fh_capture).
              .usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc,
#endif
              .width = size.native_fb_width,
              .height = size.native_fb_height,
              .presentMode = presentMode,
          },
      .depthFormat = wgpu::TextureFormat::Depth32Float,
      .msaaSamples = g_config.msaa,
      .textureAnisotropy = g_config.maxTextureAnisotropy,
  };
  create_copy_pipeline();
  create_resample_pipeline();
  gpu_prof::initialize();
  resize_swapchain(size.fb_width, size.fb_height, size.native_fb_width, size.native_fb_height, true);
  g_initialized = true;
  return true;
}

void shutdown() {
  g_initialized = false;
  gfx::gpu_synchronize();
  gpu_prof::shutdown();
  g_CopyBindGroupLayout = {};
  g_CopyPipeline = {};
  g_CopyPremultipliedAlphaPipeline = {};
  g_CopyBindGroup = {};
  g_ResampleBindGroupLayout = {};
  g_ResamplePipeline = {};
  g_ResampleUniformBuffer = {};
  g_ResampleUniformBuffer2 = {};
  g_resampledFrameBuffer = {};
  g_fsrEasuBuffer = {};
  g_ResampleEasuPipeline = {};
  g_ResampleRcasPipeline = {};
  g_frameBuffer = {};
  g_frameBufferResolved = {};
  g_depthBuffer = {};
  g_normalBuffer = {};
  g_graphicsConfig.normalBuffer = false;
  g_queue = {};
  g_surface = {};
  g_device = {};
  g_adapter = {};
  g_instance = {};
  cache_shutdown();
}

void release_surface() noexcept {
  gfx::gpu_synchronize();
  {
    window::SurfaceLock surfaceLock;
    release_surface_locked();
  }
}

static void resize_swapchain_internal(uint32_t width, uint32_t height, uint32_t nativeWidth, uint32_t nativeHeight,
                                      bool force) {
  if (!g_surface || !g_device || width == 0 || height == 0 || nativeHeight == 0 || nativeWidth == 0) {
    return;
  }
  const bool sizeChanged = g_graphicsConfig.surfaceConfiguration.width != nativeWidth ||
                           g_graphicsConfig.surfaceConfiguration.height != nativeHeight ||
                           g_frameBuffer.size.width != width || g_frameBuffer.size.height != height;
  if (!force && !sizeChanged) {
    return;
  }
  if (sizeChanged) {
    gx::clear_copy_texture_cache();
    gfx::clear_caches();
  }
  g_graphicsConfig.surfaceConfiguration.width = nativeWidth;
  g_graphicsConfig.surfaceConfiguration.height = nativeHeight;
  if (g_surfaceCapabilities.presentModeCount != 0) {
    // The right mode depends on windowed vs fullscreen (see select_present_mode), so pick it again here.
    g_graphicsConfig.surfaceConfiguration.presentMode = select_present_mode(g_surfaceCapabilities);
  }
  auto surfaceConfiguration = g_graphicsConfig.surfaceConfiguration;
  surfaceConfiguration.device = g_device;
  {
    window::SurfaceLock surfaceLock;
    g_surface.Configure(&surfaceConfiguration);
  }
  g_frameBuffer = create_render_texture(width, height, true);
  g_frameBufferResolved = create_render_texture(width, height, false);
  g_depthBuffer = create_depth_texture(width, height);
  if (g_graphicsConfig.normalBuffer) {
    g_normalBuffer = create_normal_texture(width, height);
  }
  g_CopyBindGroup = create_copy_bind_group(present_source());
}

bool refresh_surface(bool recreate) {
  gfx::gpu_synchronize();
  if (!g_instance || !g_device) {
    return false;
  }
  if (!window::is_presentable()) {
    {
      window::SurfaceLock surfaceLock;
      release_surface_locked();
    }
    return false;
  }
  if ((!g_surface || recreate) && !create_surface()) {
    return false;
  }
  uint32_t width = g_graphicsConfig.surfaceConfiguration.width;
  uint32_t height = g_graphicsConfig.surfaceConfiguration.height;
  uint32_t nativeWidth = width;
  uint32_t nativeHeight = height;
  if (window::get_sdl_window() != nullptr) {
    const auto size = window::get_window_size();
    width = size.fb_width;
    height = size.fb_height;
    nativeWidth = size.native_fb_width;
    nativeHeight = size.native_fb_height;
  }
  if (width != 0 && height != 0) {
    resize_swapchain_internal(width, height, nativeWidth, nativeHeight, true);
  }
  return true;
}

void resize_swapchain(uint32_t width, uint32_t height, uint32_t nativeWidth, uint32_t nativeHeight, bool force) {
  gfx::gpu_synchronize();
  resize_swapchain_internal(width, height, nativeWidth, nativeHeight, force);
}
} // namespace aurora::webgpu

void aurora_enable_vsync(const bool enabled) {
  aurora::webgpu::g_vsyncEnabled.store(enabled, std::memory_order_release);
  aurora::webgpu::g_graphicsConfig.surfaceConfiguration.presentMode =
      aurora::webgpu::select_present_mode(aurora::webgpu::g_surfaceCapabilities);
  aurora::window::push_custom_event(aurora::window::CustomEvent::RefreshSurface);
}

// 0 = off, 1 = SGSR (edge-adaptive), 2 = lite (1 bilinear + 1 gather, clamped local-contrast sharpen)
extern "C" void aurora_fh_set_photo_filter(int id) { aurora::webgpu::g_fhPhotoFilter.store(id < 0 || id > 20 ? -1 : id, std::memory_order_relaxed); }
extern "C" void aurora_fh_set_filter_strength(int pct) { aurora::webgpu::g_fhFilterStrength.store(pct < 5 ? 5 : pct > 100 ? 100 : pct, std::memory_order_relaxed); }
extern "C" void aurora_fh_set_filter2(int id, int pct) {
  if (id < 0 || id > 20) id = 0;
  pct = pct < 5 ? 5 : pct > 100 ? 100 : pct;
  aurora::webgpu::g_fhFilter2.store(id * 32 + pct / 5, std::memory_order_relaxed);
}
extern "C" void aurora_fh_set_game_filter(int id) { aurora::webgpu::g_fhGameFilter.store(id < 0 || id > 20 ? 0 : id, std::memory_order_relaxed); }
extern "C" void aurora_fh_set_fsr(int on) { aurora::webgpu::g_fhFsr.store(on < 0 ? 0 : (on > 2 ? 2 : on), std::memory_order_relaxed); }
