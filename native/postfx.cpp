#include <atomic>
#include <algorithm>
#include "postfx.hpp"

#include "../webgpu/gpu.hpp"

#include <aurora/gfx.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace aurora::gfx::postfx {
namespace {
using webgpu::g_device;
using webgpu::TextureWithSampler;

constexpr const char* kShader = R"""(
@group(0) @binding(0) var samp: sampler;
@group(0) @binding(1) var src: texture_2d<f32>;
@group(0) @binding(2) var bloomTex: texture_2d<f32>;
@group(0) @binding(3) var clarTex: texture_2d<f32>;
@group(0) @binding(4) var aoTex: texture_2d<f32>;
@group(0) @binding(5) var depthTex: texture_depth_2d;
@group(0) @binding(6) var<uniform> P: Params;

struct Params {
    ao_strength: f32,
    ao_radius: f32,
    bloom: f32,
    exposure: f32,
    saturation: f32,
    contrast: f32,
    black: f32,
    clarity: f32,
    sharpen: f32,
    vignette: f32,
    warmth: f32,
    debug: f32,
    fog_amount: f32,
    fog_start: f32,
    shafts: f32,
    time: f32,
    pa: f32,
    pb: f32,
    pc: f32,
    pd: f32,
    pe: f32,
    pf: f32,
    sun_x: f32,
    sun_y: f32,
    sun_z: f32,
    sun_valid: f32,
    sun_strength: f32,
    sun_len: f32,
    sun_thick: f32,
    pad0: f32,
    pad1: f32,
    pad2: f32,
};

struct VOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> VOut {
    var p = array<vec2<f32>, 3>(vec2(-1.0, 1.0), vec2(-1.0, -3.0), vec2(3.0, 1.0));
    var t = array<vec2<f32>, 3>(vec2(0.0, 0.0), vec2(0.0, 2.0), vec2(2.0, 0.0));
    var o: VOut;
    o.pos = vec4<f32>(p[i], 0.0, 1.0);
    o.uv = t[i];
    return o;
}

fn to_lin(c: vec3<f32>) -> vec3<f32> { return pow(max(c, vec3(0.0)), vec3(2.2)); }
fn to_gam(c: vec3<f32>) -> vec3<f32> { return pow(max(c, vec3(0.0)), vec3(1.0 / 2.2)); }
fn luma(c: vec3<f32>) -> f32 { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }

fn bright(c: vec3<f32>) -> vec3<f32> {
    let l = to_lin(c);
    let y = luma(l);
    let knee = 0.2;
    let thr = 0.45;
    var s = clamp(y - thr + knee, 0.0, 2.0 * knee);
    s = s * s / (4.0 * knee + 1e-4);
    let w = max(s, y - thr) / max(y, 1e-4);
    return l * w;
}

@fragment
fn fs_bright(in: VOut) -> @location(0) vec4<f32> {
    let px = 1.0 / vec2<f32>(textureDimensions(src));
    var acc = bright(textureSample(src, samp, in.uv).rgb) * 0.25;
    acc += bright(textureSample(src, samp, in.uv + px * vec2(-1.5, -1.5)).rgb) * 0.1875;
    acc += bright(textureSample(src, samp, in.uv + px * vec2( 1.5, -1.5)).rgb) * 0.1875;
    acc += bright(textureSample(src, samp, in.uv + px * vec2(-1.5,  1.5)).rgb) * 0.1875;
    acc += bright(textureSample(src, samp, in.uv + px * vec2( 1.5,  1.5)).rgb) * 0.1875;
    return vec4(acc, 1.0);
}

@fragment
fn fs_down(in: VOut) -> @location(0) vec4<f32> {
    let px = 1.0 / vec2<f32>(textureDimensions(src));
    var acc = textureSample(src, samp, in.uv + px * vec2(-1.5, -1.5)).rgb;
    acc += textureSample(src, samp, in.uv + px * vec2( 1.5, -1.5)).rgb;
    acc += textureSample(src, samp, in.uv + px * vec2(-1.5,  1.5)).rgb;
    acc += textureSample(src, samp, in.uv + px * vec2( 1.5,  1.5)).rgb;
    return vec4(acc * 0.25, 1.0);
}

fn blur(uv: vec2<f32>, dir: vec2<f32>) -> vec4<f32> {
    let px = dir / vec2<f32>(textureDimensions(src));
    var acc = textureSample(src, samp, uv) * 0.2270270;
    acc += textureSample(src, samp, uv + px * 1.3846154) * 0.3162162;
    acc += textureSample(src, samp, uv - px * 1.3846154) * 0.3162162;
    acc += textureSample(src, samp, uv + px * 3.2307692) * 0.0702703;
    acc += textureSample(src, samp, uv - px * 3.2307692) * 0.0702703;
    return acc;
}

@fragment
fn fs_blur_h(in: VOut) -> @location(0) vec4<f32> { return blur(in.uv, vec2(1.0, 0.0)); }

@fragment
fn fs_blur_v(in: VOut) -> @location(0) vec4<f32> { return blur(in.uv, vec2(0.0, 1.0)); }

fn dload(p: vec2<i32>, dims: vec2<i32>) -> f32 {
    return textureLoad(depthTex, clamp(p, vec2(0), dims - vec2(1)), 0);
}

@fragment
fn fs_ao(in: VOut) -> @location(0) vec4<f32> {
    let dims = vec2<i32>(textureDimensions(depthTex));
    let pc = vec2<i32>(in.uv * vec2<f32>(dims));
    let dc = dload(pc, dims);
    let fp = in.pos.xy;
    if (dc < 1e-6) {
        return vec4(1.0);
    }
    let noise = fract(52.9829189 * fract(dot(fp, vec2(0.06711056, 0.00583715))));
    let baseR = P.ao_radius * f32(dims.y);
    var occ = 0.0;
    let n = 10;
    for (var k = 0; k < n; k++) {
        let fk = (f32(k) + noise) / f32(n);
        let ang = (f32(k) * 2.39996 + noise * 6.2831853);
        let r = baseR * (0.15 + 0.85 * fk * fk);
        let o = vec2<i32>(vec2(cos(ang), sin(ang)) * r);
        let da = dload(pc + o, dims);
        let db = dload(pc - o, dims);
        let rel = ((da + db) * 0.5 - dc) / dc;
        let ra = (da - dc) / dc;
        let rb = (db - dc) / dc;
        let range = (1.0 - smoothstep(0.6, 1.5, ra)) * (1.0 - smoothstep(0.6, 1.5, rb));
        occ += smoothstep(0.004, 0.06, rel) * range;
    }
    let ao = clamp(1.0 - occ / f32(n) * P.ao_strength, 0.0, 1.0);
    let sh = sun_shadow(in.uv, fp);
    return vec4(ao, sh, ao, 1.0);
}

fn view_z(d: f32) -> f32 { return P.pf / (d - P.pe); }

fn view_pos(uv: vec2<f32>, d: f32) -> vec3<f32> {
    let z = view_z(d);
    let nx = uv.x * 2.0 - 1.0;
    let ny = 1.0 - uv.y * 2.0;
    return vec3(-z * (nx + P.pb) / P.pa, -z * (ny + P.pd) / P.pc, z);
}

fn to_uv(p: vec3<f32>) -> vec2<f32> {
    let w = -p.z;
    let nx = (P.pa * p.x + P.pb * p.z) / w;
    let ny = (P.pc * p.y + P.pd * p.z) / w;
    return vec2(nx * 0.5 + 0.5, 0.5 - ny * 0.5);
}

fn sun_shadow(uv: vec2<f32>, fp: vec2<f32>) -> f32 {
    if (P.sun_valid < 0.5 || P.sun_strength <= 0.0 || abs(P.pa) < 1e-6) {
        return 1.0;
    }
    let dims = vec2<i32>(textureDimensions(depthTex));
    let d0 = dload(vec2<i32>(uv * vec2<f32>(dims)), dims);
    if (d0 < 1e-6) {
        return 1.0;
    }
    let p = view_pos(uv, d0);
    let L = normalize(vec3(P.sun_x, P.sun_y, P.sun_z));
    let noise = fract(52.9829189 * fract(dot(fp, vec2(0.06711056, 0.00583715))));
    let dist = -p.z;
    let bias = 0.002 * dist + 0.4;
    var lit = 1.0;
    let steps = 16;
    for (var k = 0; k < steps; k++) {
        let f = (f32(k) + noise) / f32(steps);
        let t = P.sun_len * f * f + bias;
        let q = p + L * t;
        if (q.z >= -0.1) {
            break;
        }
        let quv = to_uv(q);
        if (quv.x < 0.0 || quv.x > 1.0 || quv.y < 0.0 || quv.y > 1.0) {
            break;
        }
        let ds = dload(vec2<i32>(quv * vec2<f32>(dims)), dims);
        if (ds < 1e-6) {
            continue;
        }
        let sz = view_z(ds);
        let diff = sz - q.z;
        let thick = P.sun_thick * (1.0 + dist * 0.004);
        if (diff > bias && diff < thick) {
            lit = 0.0;
            break;
        }
    }
    let fade = 1.0 - smoothstep(0.6, 0.98, max(abs(uv.x * 2.0 - 1.0), abs(uv.y * 2.0 - 1.0)));
    return mix(1.0, lit, fade);
}

fn aces(x: vec3<f32>) -> vec3<f32> {
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), vec3(0.0), vec3(1.0));
}

@fragment
fn fs_composite(in: VOut) -> @location(0) vec4<f32> {
    let px = 1.0 / vec2<f32>(textureDimensions(src));
    let c0 = textureSample(src, samp, in.uv).rgb;
    let nb = textureSample(src, samp, in.uv + vec2(px.x, 0.0)).rgb
           + textureSample(src, samp, in.uv - vec2(px.x, 0.0)).rgb
           + textureSample(src, samp, in.uv + vec2(0.0, px.y)).rgb
           + textureSample(src, samp, in.uv - vec2(0.0, px.y)).rgb;
    var g = clamp(c0 + (c0 - nb * 0.25) * P.sharpen, vec3(0.0), vec3(1.0));

    let clar = textureSample(clarTex, samp, in.uv).rgb;
    let dl = luma(g) - luma(clar);
    g = clamp(g + vec3(dl) * P.clarity, vec3(0.0), vec3(1.0));

    let aoS = textureSample(aoTex, samp, in.uv);
    let ao = aoS.r;
    let sunVis = aoS.g;
    if (P.debug > 0.5 && P.debug < 1.5) {
        return vec4(vec3(ao), 1.0);
    }
    if (P.debug > 1.5 && P.debug < 2.5) {
        return vec4(vec3(sunVis), 1.0);
    }

    var lin = to_lin(g) * ao;
    lin = lin * mix(1.0 - P.sun_strength, 1.0, sunVis);

    let dims = vec2<i32>(textureDimensions(depthTex));
    let d = dload(vec2<i32>(in.uv * vec2<f32>(dims)), dims);
    let far = select(1.0 - smoothstep(0.0, P.fog_start, d), 1.0, d < 1e-6);
    let fogCol = to_lin(clar);
    lin = mix(lin, fogCol * vec3(1.02, 1.03, 1.08), far * P.fog_amount);

    lin = lin + textureSample(bloomTex, samp, in.uv).rgb * P.bloom;

    let y0 = luma(lin);
    let shadowTint = vec3(1.0 - 0.04 * P.warmth, 1.0, 1.0 + 0.06 * P.warmth);
    let highTint = vec3(1.0 + 0.06 * P.warmth, 1.0 + 0.01 * P.warmth, 1.0 - 0.06 * P.warmth);
    lin = lin * mix(shadowTint, highTint, smoothstep(0.03, 0.5, y0));

    var mapped = aces(lin * P.exposure);
    if (P.pad0 > 0.5) {
        // plain mode (PC extras): the picture is untouched below 0.75; only what bloom pushes above rolls off softly
        let over = max(lin - vec3(0.75), vec3(0.0));
        mapped = min(lin, vec3(0.75)) + 0.25 * (vec3(1.0) - exp(-over * 4.0));
    }
    let y = luma(mapped);
    mapped = max(mix(vec3(y), mapped, P.saturation), vec3(0.0));

    var o = to_gam(mapped);
    o = max(o - vec3(P.black), vec3(0.0)) / (1.0 - P.black);
    o = mix(o, o * o * (3.0 - 2.0 * o), P.contrast);

    let dv = in.uv - vec2(0.5, 0.5);
    o = o * (1.0 - smoothstep(0.3, 0.9, dot(dv, dv) * 2.2) * P.vignette);

    return vec4(clamp(o, vec3(0.0), vec3(1.0)), 1.0);
}
)""";

struct Params {
  float aoStrength = 1.6f;
  float aoRadius = 0.035f;
  float bloom = 1.0f;
  float exposure = 1.0f;
  float saturation = 1.3f;
  float contrast = 0.35f;
  float black = 0.03f;
  float clarity = 0.45f;
  float sharpen = 0.6f;
  float vignette = 0.38f;
  float warmth = 1.0f;
  float debug = 0.0f;
  float fogAmount = 0.0f;
  float fogStart = 0.002f;
  float shafts = 0.0f;
  float time = 0.0f;
  float proj[6] = {0, 0, 0, 0, 0, 0};
  float sun[4] = {0, 0, 0, 0};
  float sunStrength = 0.45f;
  float sunLen = 120.0f;
  float sunThick = 25.0f;
  float pad[3] = {0, 0, 0};
};

struct Payload {
  float proj[6];
  float sun[4];
};

struct State {
  EncoderTaskId task = InvalidEncoderTask;
  bool built = false;
  wgpu::BindGroupLayout bgl;
  wgpu::RenderPipeline bright;
  wgpu::RenderPipeline down;
  wgpu::RenderPipeline blurH;
  wgpu::RenderPipeline blurV;
  wgpu::RenderPipeline ao;
  wgpu::RenderPipeline composite;
  wgpu::Buffer params;
  wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
  uint32_t width = 0;
  uint32_t height = 0;
  wgpu::Texture depthTexture;
  TextureWithSampler scene;
  TextureWithSampler bA;
  TextureWithSampler bB;
  TextureWithSampler cA;
  TextureWithSampler cB;
  TextureWithSampler aoA;
  TextureWithSampler aoB;
  wgpu::BindGroup gBright;
  wgpu::BindGroup gBloomH;
  wgpu::BindGroup gBloomV;
  wgpu::BindGroup gDown;
  wgpu::BindGroup gClarH;
  wgpu::BindGroup gClarV;
  wgpu::BindGroup gAo;
  wgpu::BindGroup gAoH;
  wgpu::BindGroup gAoV;
  wgpu::BindGroup gComposite;
  Params values;
  int pollCounter = 0;
};

State g_state;

// PC extras, set live from the settings menu: 0 = off.
std::atomic<int> g_pcAo{0}, g_pcBloom{0}, g_pcContact{0};

wgpu::RenderPipeline make_pipeline(const wgpu::ShaderModule& module, const wgpu::PipelineLayout& layout,
                                   const char* entry, wgpu::TextureFormat format) {
  const std::array targets{wgpu::ColorTargetState{
      .format = format,
      .writeMask = wgpu::ColorWriteMask::All,
  }};
  const wgpu::FragmentState fragment{
      .module = module,
      .entryPoint = entry,
      .targetCount = targets.size(),
      .targets = targets.data(),
  };
  const wgpu::RenderPipelineDescriptor desc{
      .label = entry,
      .layout = layout,
      .vertex = wgpu::VertexState{.module = module, .entryPoint = "vs_main"},
      .primitive = wgpu::PrimitiveState{.topology = wgpu::PrimitiveTopology::TriangleList},
      .multisample = wgpu::MultisampleState{.count = 1, .mask = UINT32_MAX},
      .fragment = &fragment,
  };
  return g_device.CreateRenderPipeline(&desc);
}

wgpu::BindGroupLayoutEntry tex_entry(uint32_t binding) {
  return wgpu::BindGroupLayoutEntry{
      .binding = binding,
      .visibility = wgpu::ShaderStage::Fragment,
      .texture = wgpu::TextureBindingLayout{.sampleType = wgpu::TextureSampleType::Float,
                                            .viewDimension = wgpu::TextureViewDimension::e2D},
  };
}

void build_pipelines(wgpu::TextureFormat format) {
  wgpu::ShaderSourceWGSL source{};
  source.code = kShader;
  const wgpu::ShaderModuleDescriptor moduleDesc{.nextInChain = &source, .label = "PostFX"};
  const auto module = g_device.CreateShaderModule(&moduleDesc);
  const std::array entries{
      wgpu::BindGroupLayoutEntry{
          .binding = 0,
          .visibility = wgpu::ShaderStage::Fragment,
          .sampler = wgpu::SamplerBindingLayout{.type = wgpu::SamplerBindingType::Filtering},
      },
      tex_entry(1),
      tex_entry(2),
      tex_entry(3),
      tex_entry(4),
      wgpu::BindGroupLayoutEntry{
          .binding = 5,
          .visibility = wgpu::ShaderStage::Fragment,
          .texture = wgpu::TextureBindingLayout{.sampleType = wgpu::TextureSampleType::Depth,
                                                .viewDimension = wgpu::TextureViewDimension::e2D},
      },
      wgpu::BindGroupLayoutEntry{
          .binding = 6,
          .visibility = wgpu::ShaderStage::Fragment,
          .buffer = wgpu::BufferBindingLayout{.type = wgpu::BufferBindingType::Uniform,
                                              .minBindingSize = sizeof(Params)},
      },
  };
  const wgpu::BindGroupLayoutDescriptor bglDesc{.entryCount = entries.size(), .entries = entries.data()};
  g_state.bgl = g_device.CreateBindGroupLayout(&bglDesc);
  const wgpu::PipelineLayoutDescriptor layoutDesc{.bindGroupLayoutCount = 1, .bindGroupLayouts = &g_state.bgl};
  const auto layout = g_device.CreatePipelineLayout(&layoutDesc);
  g_state.bright = make_pipeline(module, layout, "fs_bright", format);
  g_state.down = make_pipeline(module, layout, "fs_down", format);
  g_state.blurH = make_pipeline(module, layout, "fs_blur_h", format);
  g_state.blurV = make_pipeline(module, layout, "fs_blur_v", format);
  g_state.ao = make_pipeline(module, layout, "fs_ao", format);
  g_state.composite = make_pipeline(module, layout, "fs_composite", format);
  const wgpu::BufferDescriptor bufDesc{
      .label = "PostFX params",
      .usage = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst,
      .size = sizeof(Params),
  };
  g_state.params = g_device.CreateBuffer(&bufDesc);
  g_state.format = format;
  g_state.built = true;
}

wgpu::BindGroup make_group(const TextureWithSampler& a, const TextureWithSampler& b, const TextureWithSampler& c,
                           const TextureWithSampler& d) {
  const wgpu::TextureViewDescriptor depthViewDesc{
      .dimension = wgpu::TextureViewDimension::e2D,
      .aspect = wgpu::TextureAspect::DepthOnly,
  };
  const auto depthView = webgpu::g_depthBuffer.texture.CreateView(&depthViewDesc);
  const std::array entries{
      wgpu::BindGroupEntry{.binding = 0, .sampler = a.sampler},
      wgpu::BindGroupEntry{.binding = 1, .textureView = a.view},
      wgpu::BindGroupEntry{.binding = 2, .textureView = b.view},
      wgpu::BindGroupEntry{.binding = 3, .textureView = c.view},
      wgpu::BindGroupEntry{.binding = 4, .textureView = d.view},
      wgpu::BindGroupEntry{.binding = 5, .textureView = depthView},
      wgpu::BindGroupEntry{.binding = 6, .buffer = g_state.params, .size = sizeof(Params)},
  };
  const wgpu::BindGroupDescriptor desc{.layout = g_state.bgl, .entryCount = entries.size(), .entries = entries.data()};
  return g_device.CreateBindGroup(&desc);
}

void ensure_targets(uint32_t width, uint32_t height) {
  if (g_state.scene.texture && g_state.width == width && g_state.height == height &&
      g_state.depthTexture.Get() == webgpu::g_depthBuffer.texture.Get()) {
    return;
  }
  const uint32_t qw = width / 4 > 0 ? width / 4 : 1;
  const uint32_t qh = height / 4 > 0 ? height / 4 : 1;
  const uint32_t hw = width / 2 > 0 ? width / 2 : 1;
  const uint32_t hh = height / 2 > 0 ? height / 2 : 1;
  auto& s = g_state;
  s.scene = webgpu::create_render_texture(width, height, false);
  s.bA = webgpu::create_render_texture(qw, qh, false);
  s.bB = webgpu::create_render_texture(qw, qh, false);
  s.cA = webgpu::create_render_texture(qw, qh, false);
  s.cB = webgpu::create_render_texture(qw, qh, false);
  s.aoA = webgpu::create_render_texture(hw, hh, false);
  s.aoB = webgpu::create_render_texture(hw, hh, false);
  s.gBright = make_group(s.scene, s.scene, s.scene, s.scene);
  s.gBloomH = make_group(s.bA, s.scene, s.scene, s.scene);
  s.gBloomV = make_group(s.bB, s.scene, s.scene, s.scene);
  s.gDown = make_group(s.scene, s.scene, s.scene, s.scene);
  s.gClarH = make_group(s.cA, s.scene, s.scene, s.scene);
  s.gClarV = make_group(s.cB, s.scene, s.scene, s.scene);
  s.gAo = make_group(s.scene, s.scene, s.scene, s.scene);
  s.gAoH = make_group(s.aoA, s.scene, s.scene, s.scene);
  s.gAoV = make_group(s.aoB, s.scene, s.scene, s.scene);
  s.gComposite = make_group(s.scene, s.bA, s.cA, s.aoA);
  s.width = width;
  s.height = height;
  s.depthTexture = webgpu::g_depthBuffer.texture;
}

void run_pass(const wgpu::CommandEncoder& cmd, const wgpu::TextureView& target, const wgpu::RenderPipeline& pipeline,
              const wgpu::BindGroup& bindGroup, const char* label) {
  const std::array attachments{wgpu::RenderPassColorAttachment{
      .view = target,
      .loadOp = wgpu::LoadOp::Clear,
      .storeOp = wgpu::StoreOp::Store,
      .clearValue = {0.0, 0.0, 0.0, 1.0},
  }};
  const wgpu::RenderPassDescriptor desc{
      .label = label,
      .colorAttachmentCount = attachments.size(),
      .colorAttachments = attachments.data(),
  };
  const auto pass = cmd.BeginRenderPass(&desc);
  pass.SetPipeline(pipeline);
  pass.SetBindGroup(0, bindGroup);
  pass.Draw(3);
  pass.End();
}

void poll_tuning() {
  if (g_state.pollCounter-- > 0) {
    return;
  }
  g_state.pollCounter = 30;
  FILE* f = fopen("/sdcard/Android/data/dev.foxhollow.pocket.remaster/files/postfx.txt", "r");
  if (f == nullptr) {
    return;
  }
  float v[18];
  const int n = fscanf(f, "%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f", &v[0], &v[1], &v[2], &v[3], &v[4],
                       &v[5], &v[6], &v[7], &v[8], &v[9], &v[10], &v[11], &v[12], &v[13], &v[14], &v[15], &v[16],
                       &v[17]);
  fclose(f);
  if (n == 18) {
    auto& p = g_state.values;
    p.aoStrength = v[0];
    p.aoRadius = v[1];
    p.bloom = v[2];
    p.exposure = v[3];
    p.saturation = v[4];
    p.contrast = v[5];
    p.black = v[6];
    p.clarity = v[7];
    p.sharpen = v[8];
    p.vignette = v[9];
    p.warmth = v[10];
    p.debug = v[11];
    p.fogAmount = v[12];
    p.fogStart = v[13];
    p.shafts = v[14];
    p.sunStrength = v[15];
    p.sunLen = v[16];
    p.sunThick = v[17];
  }
}

void encode(const EncoderTaskContext& ctx, const wgpu::CommandEncoder& cmd, const void* payload, size_t payloadSize,
            void*) {
  const auto& fb = webgpu::g_frameBuffer;
  if (!fb.texture || !webgpu::g_depthBuffer.texture || fb.size.width == 0 || fb.size.height == 0 ||
      webgpu::g_graphicsConfig.msaaSamples != 1) {
    return;
  }
  if (!g_state.built || g_state.format != fb.format) {
    build_pipelines(fb.format);
    g_state.width = 0;
    g_state.scene = {};
  }
  ensure_targets(fb.size.width, fb.size.height);
  poll_tuning();
  if (const int ao = g_pcAo.load(), bloom = g_pcBloom.load(), contact = g_pcContact.load(); ao || bloom || contact) {
    static const float kAo[] = {0.f, 1.0f, 1.6f, 2.3f};
    static const float kBloom[] = {0.f, 0.35f, 0.7f, 1.1f};
    auto& p = g_state.values;
    const float t = p.time;
    p = Params{};
    p.time = t;
    p.aoStrength = kAo[std::clamp(ao, 0, 3)];
    p.bloom = kBloom[std::clamp(bloom, 0, 3)];
    p.sunStrength = contact ? 0.4f : 0.f;
    p.saturation = 1.f;
    p.contrast = p.black = p.clarity = p.sharpen = p.vignette = p.warmth = 0.f;
    p.pad[0] = 1.f;
  }
  g_state.values.time += 1.0f / 60.0f;
  if (payload != nullptr && payloadSize >= sizeof(Payload)) {
    Payload pl;
    std::memcpy(&pl, payload, sizeof(Payload));
    std::memcpy(g_state.values.proj, pl.proj, sizeof(pl.proj));
    std::memcpy(g_state.values.sun, pl.sun, sizeof(pl.sun));
  }
  ctx.queue.WriteBuffer(g_state.params, 0, &g_state.values, sizeof(Params));

  auto& s = g_state;
  const wgpu::TexelCopyTextureInfo copySrc{.texture = fb.texture};
  const wgpu::TexelCopyTextureInfo copyDst{.texture = s.scene.texture};
  const wgpu::Extent3D size{.width = fb.size.width, .height = fb.size.height, .depthOrArrayLayers = 1};
  cmd.CopyTextureToTexture(&copySrc, &copyDst, &size);

  run_pass(cmd, s.aoA.view, s.ao, s.gAo, "PostFX AO");
  run_pass(cmd, s.aoB.view, s.blurH, s.gAoH, "PostFX AO blur H");
  run_pass(cmd, s.aoA.view, s.blurV, s.gAoV, "PostFX AO blur V");

  run_pass(cmd, s.bA.view, s.bright, s.gBright, "PostFX bright");
  run_pass(cmd, s.bB.view, s.blurH, s.gBloomH, "PostFX bloom H");
  run_pass(cmd, s.bA.view, s.blurV, s.gBloomV, "PostFX bloom V");
  run_pass(cmd, s.bB.view, s.blurH, s.gBloomH, "PostFX bloom H2");
  run_pass(cmd, s.bA.view, s.blurV, s.gBloomV, "PostFX bloom V2");

  run_pass(cmd, s.cA.view, s.down, s.gDown, "PostFX clarity down");
  run_pass(cmd, s.cB.view, s.blurH, s.gClarH, "PostFX clarity H");
  run_pass(cmd, s.cA.view, s.blurV, s.gClarV, "PostFX clarity V");

  run_pass(cmd, fb.view, s.composite, s.gComposite, "PostFX composite");
}
} // namespace

bool enabled() {
  static int cached = -1;
  if (cached < 0) {
    const char* v = getenv("FOXHOLLOW_POSTFX");
    cached = (v != nullptr && v[0] == '1') ? 1 : 0;
  }
  return cached != 0 || g_pcAo.load() || g_pcBloom.load() || g_pcContact.load();
}
} // namespace aurora::gfx::postfx

extern "C" int aurora_fh_remaster_enabled(void) {
  // Read once: this is asked on every fog change, and an environment lookup is slow on Windows.
  static const char* const v = getenv("FOXHOLLOW_REMASTER");
  return (v != nullptr && v[0] == '1') ? 1 : 0;
}

extern "C" float g_fhPersp[6];

extern "C" void aurora_fh_postfx_pc(int ao, int bloom, int contact) {
  aurora::gfx::postfx::g_pcAo = ao;
  aurora::gfx::postfx::g_pcBloom = bloom;
  aurora::gfx::postfx::g_pcContact = contact;
}
extern "C" int aurora_fh_postfx_wanted(void) { return aurora_fh_remaster_enabled() || aurora::gfx::postfx::enabled(); }

extern "C" float g_fhLodBias = 0.0f;

static void fh_poll_sharp() {
  static int frame = 0;
  static bool init = false;
  if (!init) {
    init = true;
    const char* v = getenv("FOXHOLLOW_REMASTER");
    if (v != nullptr && v[0] == '1') {
      g_fhLodBias = -1.0f;
    }
  }
#ifdef _WIN32
  return; // the file below only exists on Android
#endif
  if ((frame++ % 30) != 0) {
    return;
  }
  FILE* f = std::fopen("/sdcard/Android/data/dev.foxhollow.pocket.remaster/files/sharp.txt", "r");
  if (f == nullptr) {
    return;
  }
  float b = 0.0f;
  if (std::fscanf(f, "%f", &b) == 1) {
    g_fhLodBias = b;
  }
  std::fclose(f);
}

extern "C" void aurora_fh_postfx_scene_sun(float x, float y, float z, int valid) {
  using namespace aurora::gfx;
  using namespace aurora::gfx::postfx;
  fh_poll_sharp();
  if (!enabled()) {
    return;
  }
  if (g_state.task == InvalidEncoderTask) {
    const EncoderTaskDescriptor desc{.label = "PostFX", .callback = encode};
    g_state.task = register_encoder_task_type(desc);
  }
  Payload pl{};
  std::memcpy(pl.proj, g_fhPersp, sizeof(pl.proj));
  pl.sun[0] = x;
  pl.sun[1] = y;
  pl.sun[2] = z;
  pl.sun[3] = valid ? 1.0f : 0.0f;
  push_encoder_task(g_state.task, &pl, sizeof(pl));
}

extern "C" void aurora_fh_postfx_scene(void) { aurora_fh_postfx_scene_sun(0.0f, 1.0f, 0.0f, 0); }
