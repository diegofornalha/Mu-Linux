// Capa Gfx, común a los backends. El estado del pipeline fijo (alpha test,
// niebla, texture env, matrices, color actual) se guarda en RenderState y lo
// aplican los shaders; lo que existe en el dispositivo va por GfxDevice.
// Antes de cada cambio se envía el lote pendiente, para no alterar el orden.
#include "render/Gfx.h"
#include "rhi/GfxDevice.h"
#include "render/BufferedDraw.h"
#include "render/RenderProfile.h"
#include "render/RenderState.h"
#include "render/TerrainDraw.h"
#include "render/RenderBackend.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace Gfx {
namespace {
bool mipmaps=false,bicubic=false;
// Lo que el shader necesita saber de cada textura: wrap pedido (S, T; sin
// entrada, el default de GL, repetir) y si es una imagen de archivo.
struct Traits { bool s=true,t=true,smooth=false; };
std::unordered_map<Texture,Traits> traits;
void UpdateTraits() {
    auto& s=RenderState::Mutable();
    const auto it=traits.find(s.texture);
    const Traits w=it==traits.end() ? Traits{} : it->second;
    if (s.textureRepeat[0]==w.s && s.textureRepeat[1]==w.t && s.textureSmooth==w.smooth) return;
    s.textureRepeat[0]=w.s;s.textureRepeat[1]=w.t;s.textureSmooth=w.smooth;
    if (mipmaps || bicubic) RenderState::TouchMaterial();
}
bool MaterialCap(Cap cap) { return cap == Cap::Texture2D || cap == Cap::AlphaTest || cap == Cap::Fog; }
void CountCap(Cap cap) {
    if (cap == Cap::Blend) RenderProfile::Change(RenderProfile::State::Blend);
    if (cap == Cap::DepthTest) RenderProfile::Change(RenderProfile::State::Depth);
    if (cap == Cap::Texture2D) RenderProfile::Change(RenderProfile::State::Texture);
}
void SetCap(Cap cap, bool on) {
    auto& s = RenderState::Mutable();
    bool& current = s.caps[RenderState::CapIndex(cap)];
    if (current == on) return;
    BufferedDraw::Flush();
    current = on;CountCap(cap);
    GfxDevice::ApplyCap(cap, on);
    // El filtrado de lo 3D (con depth test) y el de lo 2D son distintos: ese cap
    // también es material.
    if (MaterialCap(cap) || ((mipmaps || bicubic) && cap == Cap::DepthTest)) RenderState::TouchMaterial();
}
void MaterialChange() { BufferedDraw::Flush();RenderState::TouchMaterial(); }
void MatrixChange() { BufferedDraw::Flush(); }
// Lleva al dispositivo lo que una restauración de atributos cambió.
void ApplyDevice(const RenderState::Fixed& before) {
    const auto& s = RenderState::Get();
    for (int i = 0; i < RenderState::CapCount; ++i) {
        if (before.caps[i] == s.caps[i]) continue;
        CountCap(static_cast<Cap>(i));
        GfxDevice::ApplyCap(static_cast<Cap>(i), s.caps[i]);
        if ((mipmaps || bicubic) && static_cast<Cap>(i) == Cap::DepthTest) RenderState::TouchMaterial();
    }
    if (before.blendSource != s.blendSource || before.blendDestination != s.blendDestination) {
        RenderProfile::Change(RenderProfile::State::Blend);GfxDevice::ApplyBlend(s.blendSource, s.blendDestination);
    }
    if (before.depthFunction != s.depthFunction) { RenderProfile::Change(RenderProfile::State::Depth);GfxDevice::ApplyDepthFunc(s.depthFunction); }
    if (before.depthWrite != s.depthWrite) { RenderProfile::Change(RenderProfile::State::Depth);GfxDevice::ApplyDepthMask(s.depthWrite); }
    if (before.texture != s.texture) { RenderProfile::Change(RenderProfile::State::Texture);GfxDevice::ApplyTexture(s.texture); }
    if (std::memcmp(before.viewport, s.viewport, sizeof(s.viewport)))
        GfxDevice::ApplyViewport(s.viewport[0], s.viewport[1], s.viewport[2], s.viewport[3]);
}
}

void ResetState() {
    RenderState::Reset();
    GfxDevice::Reset();
}

void Enable(Cap cap) { SetCap(cap, true); }
void Disable(Cap cap) { SetCap(cap, false); }
bool IsEnabled(Cap cap) { return RenderState::Enabled(cap); }
void BlendFunc(Factor source, Factor destination) {
    auto& s = RenderState::Mutable();
    if (s.blendSource == source && s.blendDestination == destination) return;
    BufferedDraw::Flush();RenderProfile::Change(RenderProfile::State::Blend);
    s.blendSource = source;s.blendDestination = destination;
    GfxDevice::ApplyBlend(source, destination);
}
void DepthFunc(Compare function) {
    auto& s = RenderState::Mutable();
    if (s.depthFunction == function) return;
    BufferedDraw::Flush();RenderProfile::Change(RenderProfile::State::Depth);
    s.depthFunction = function;GfxDevice::ApplyDepthFunc(function);
}
void DepthMask(bool write) {
    auto& s = RenderState::Mutable();
    if (s.depthWrite == write) return;
    BufferedDraw::Flush();RenderProfile::Change(RenderProfile::State::Depth);
    s.depthWrite = write;GfxDevice::ApplyDepthMask(write);
}
void AlphaFunc(Compare function, float reference) {
    auto& s = RenderState::Mutable();
    if (s.alphaFunction == function && s.alphaReference == reference) return;
    MaterialChange();s.alphaFunction = function;s.alphaReference = reference;
}
void PushAttrib(unsigned attribMask) { BufferedDraw::Flush();RenderState::PushAttrib(attribMask); }
void PopAttrib() {
    BufferedDraw::Flush();
    RenderState::Fixed before;
    if (RenderState::PopAttrib(before)) {
        ApplyDevice(before);
        // Vuelve a estar ligada la textura de antes: volver a ligarla no hace
        // nada, así que sus datos se actualizan acá.
        UpdateTraits();
    }
}

void Color3f(float r, float g, float b) { BufferedDraw::Color4f(r, g, b, 1.0f); }
void Color4f(float r, float g, float b, float a) { BufferedDraw::Color4f(r, g, b, a); }
void Color4fv(const float* rgba) { BufferedDraw::Color4f(rgba[0], rgba[1], rgba[2], rgba[3]); }
void Color4ub(unsigned char r, unsigned char g, unsigned char b, unsigned char a) { BufferedDraw::Color4ub(r, g, b, a); }
void CurrentColor(float rgba[4]) { std::memcpy(rgba, RenderState::Get().color, 4 * sizeof(float)); }

void MatrixMode(Matrix mode) { RenderState::SetMatrixMode(mode); }
void PushMatrix() { MatrixChange();RenderState::PushMatrix(); }
void PopMatrix() { MatrixChange();RenderState::PopMatrix(); }
void LoadIdentity() { MatrixChange();RenderState::LoadIdentity(); }
void Translate(float x, float y, float z) { MatrixChange();RenderState::Translate(x, y, z); }
void Rotate(float degrees, float x, float y, float z) { MatrixChange();RenderState::Rotate(degrees, x, y, z); }
void Ortho2D(double left, double right, double bottom, double top) { MatrixChange();RenderState::Ortho(left, right, bottom, top, -1, 1); }
void Perspective(double fovy, double aspect, double zNear, double zFar) { MatrixChange();RenderState::Perspective(fovy, aspect, zNear, zFar); }
void GetMatrix(Matrix which, float out[16]) { std::memcpy(out, RenderState::Top(which), 16 * sizeof(float)); }

void Viewport(int x, int y, int width, int height) {
    auto& v = RenderState::Mutable().viewport;
    if (v[0] == x && v[1] == y && v[2] == width && v[3] == height) return;
    BufferedDraw::Flush();v[0] = x;v[1] = y;v[2] = width;v[3] = height;
    GfxDevice::ApplyViewport(x, y, width, height);
}
void Clip(int x, int y, int width, int height) {
    auto& c = RenderState::Mutable().clip;
    if (width < 1) width = 1;   // 0 es "sin recorte"
    if (c[0] == x && c[1] == y && c[2] == width && c[3] == height) return;
    BufferedDraw::Flush();c[0] = x;c[1] = y;c[2] = width;c[3] = height;
}
void NoClip() {
    auto& c = RenderState::Mutable().clip;
    if (c[2] == 0) return;
    BufferedDraw::Flush();c[0] = c[1] = c[2] = c[3] = 0;
}
void ClearColor(float r, float g, float b, float a) { BufferedDraw::Flush();GfxDevice::ClearColor(r, g, b, a); }
void Clear(unsigned clearMask) { BufferedDraw::Flush();GfxDevice::Clear(clearMask); }
void Flush() { BufferedDraw::Flush();GfxDevice::Flush(); }
void ClearErrors() { RenderState::TakeStackError();GfxDevice::ClearErrors(); }
namespace { bool postEffectsPending = false; }
void PostProcess(bool antialias, float sharpen) {
    const bool effects = postEffectsPending;
    postEffectsPending = false;
    if (!antialias && sharpen <= 0.0f && !effects) return;
    BufferedDraw::Flush();
    GfxDevice::PostProcess(antialias, sharpen);
}
void ReadPixelsRGB(int x, int y, int width, int height, void* out) {
    BufferedDraw::Flush();
    GfxDevice::ReadPixelsRGB(x, y, width, height, out);
}
int MaxTextureSize() { return GfxDevice::MaxTextureSize(); }
void MaxViewportDims(int out[2]) { GfxDevice::MaxViewportDims(out); }
const char* GetDeviceInfo(DeviceInfo info) { return GfxDevice::GetDeviceInfo(info); }

Texture CreateTexture() { return GfxDevice::CreateTexture(); }
void DeleteTexture(Texture texture) {
    traits.erase(texture);
    BufferedDraw::Flush();TerrainDraw::InvalidateTexture(texture);RenderProfile::ForgetTexture(texture);
    auto& s = RenderState::Mutable();if (s.texture == texture) { s.texture = 0;UpdateTraits(); }
    GfxDevice::DeleteTexture(texture);
}
void BindTexture(Texture texture) {
    auto& s = RenderState::Mutable();
    if (s.texture == texture) return;
    BufferedDraw::Flush();RenderProfile::Change(RenderProfile::State::Texture);
    s.texture = texture;GfxDevice::ApplyTexture(texture);
    UpdateTraits();
}
void TexImage2D(int components, int width, int height, Format format, const void* pixels) {
    BufferedDraw::Flush();TerrainDraw::InvalidateBoundTexture();
    GfxDevice::TexImage2D(components, width, height, format, pixels);
}
void TexSubImage2D(int x, int y, int width, int height, Format format, const void* pixels) {
    BufferedDraw::Flush();TerrainDraw::InvalidateBoundTexture();
    GfxDevice::TexSubImage2D(x, y, width, height, format, pixels);
}
void TexParameter(TexParam parameter, TexValue value) {
    BufferedDraw::Flush();TerrainDraw::InvalidateBoundTexture();
    GfxDevice::TexParameter(parameter, value);
    if (parameter == TexParam::WrapS || parameter == TexParam::WrapT) {
        auto& w=traits[RenderState::Get().texture];
        (parameter == TexParam::WrapS ? w.s : w.t) = value == TexValue::Repeat;
        UpdateTraits();
    }
}
void TexSmooth2D(bool smooth) {
    auto& t=traits[RenderState::Get().texture];
    if (t.smooth==smooth) return;
    BufferedDraw::Flush();t.smooth=smooth;UpdateTraits();
}
void SetTextureQuality(bool useMipmaps, bool useBicubic) {
    if (mipmaps==useMipmaps && bicubic==useBicubic) return;
    BufferedDraw::Flush();mipmaps=useMipmaps;bicubic=useBicubic;RenderState::TouchMaterial();
}
bool TextureMipmaps() { return mipmaps; }
bool TextureBicubic() { return bicubic; }
namespace { int multisample = 0; }
void SetMultisample(int samples) { multisample = samples; }
int Multisample() { return multisample; }
namespace { bool shadowMaps = false, depthFog = false; float shadowStrength = 0.5f; bool shadowScene = false; bool sceneEffects = false; }
void SetShadowMaps(bool enabled, float strength) { shadowMaps = enabled; shadowStrength = strength; }
bool ShadowMaps() { return shadowMaps && GfxDevice::SupportsShadowMaps(); }
void SetDepthFog(bool wanted) { depthFog = wanted; }
bool DepthFog() { return depthFog && GfxDevice::SupportsShadowMaps(); }
bool SceneEffectsSupported() { return RenderBackend::IsWebGPU() && GfxDevice::SupportsShadowMaps(); }
void SetSceneEffects(bool wanted) { sceneEffects = wanted; }
void BeginShadowScene(const float focus[3]) {
    if ((!ShadowMaps() && !DepthFog() && !(sceneEffects && SceneEffectsSupported())) || shadowScene) return;
    BufferedDraw::Flush();
    shadowScene = true;
    // Sin sombras la escena sólo sirve para la niebla: intensidad 0.
    GfxDevice::ShadowScene(true, focus, ShadowMaps() ? shadowStrength : 0.0f);
}
void Atmosphere(int mode, const float color[3], float density, float start, float empty) {
    if (!shadowScene) return;
    GfxDevice::Atmosphere(DepthFog() ? mode : 0, color, density, start, empty);
}
namespace {
bool water = true;
// Luces que se reflejan en el próximo Water(): posición y color, 8 floats c/u.
constexpr int MaxWaterLights = 16;
float waterLights[MaxWaterLights * 8];
int waterLightCount = 0;
// Barcos que levantan olas de proa: proa (x, y) y rumbo (x, y).
constexpr int MaxWaterShips = 4;
float waterShips[MaxWaterShips * 4];
int waterShipCount = 0;
}
void ToggleWater() { water = !water; }
void SetWater(bool enabled) { water = enabled; }
bool WaterEnabled() { return water && GfxDevice::SupportsShadowMaps(); }
void WaterLight(const float position[3], const float color[3], bool compact) {
    if (waterLightCount >= MaxWaterLights) return;
    // Los efectos pueden pasar dos veces por cuadro (tick y dibujo).
    for (int i = 0; i < waterLightCount; ++i) {
        const float* o = waterLights + i * 8;
        if (std::fabs(o[0] - position[0]) < 1.0f && std::fabs(o[1] - position[1]) < 1.0f && std::fabs(o[2] - position[2]) < 1.0f) return;
    }
    float* l = waterLights + waterLightCount++ * 8;
    l[0] = position[0]; l[1] = position[1]; l[2] = position[2]; l[3] = 1.0f;
    l[4] = color[0]; l[5] = color[1]; l[6] = color[2]; l[7] = compact ? 1.0f : 0.0f;
}
void WaterShip(const float bow[2], const float heading[2]) {
    if (waterShipCount >= MaxWaterShips) return;
    float* s = waterShips + waterShipCount++ * 4;
    s[0] = bow[0]; s[1] = bow[1]; s[2] = heading[0]; s[3] = heading[1];
}
float WaterSwell(float x, float y, float time, float* slopeX, float* slopeY) {
    // Igual que la primera onda de slope() en el shader del agua (WebGPU).
    const float dl = std::sqrt(0.35f * 0.35f + 0.94f * 0.94f);
    const float dx = 0.35f / dl, dy = 0.94f / dl;
    const float k = 6.2831853f / 900.0f;
    const float omega = std::sqrt(300.0f * k);
    const float maxSlope = 0.035f;
    const float phase = k * (dx * x + dy * y) - omega * time;
    if (slopeX) *slopeX = dx * maxSlope * std::cos(phase);
    if (slopeY) *slopeY = dy * maxSlope * std::cos(phase);
    return maxSlope / k * std::sin(phase);
}
void Water(float level, float time, const float sun[3], float backdropY) {
    const int count = waterLightCount;
    waterLightCount = 0;
    const int ships = waterShipCount;
    waterShipCount = 0;
    if (!WaterEnabled()) return;
    BufferedDraw::Flush();
    // [0..7] parámetros, [8] cantidad de luces, [12..] las luces.
    // [9] cantidad de barcos, [12 + 64..] los barcos.
    float params[12 + MaxWaterLights * 8 + MaxWaterShips * 4 + 12] = {level, time, sun[0], sun[1], sun[2], backdropY, 0.0f, 0.0f, (float)count, (float)ships};
    for (int i = 0; i < count * 8; ++i) params[12 + i] = waterLights[i];
    for (int i = 0; i < ships * 4; ++i) params[12 + MaxWaterLights * 8 + i] = waterShips[i];
    GfxDevice::Water(params);
}
namespace {
unsigned char waterMask[256 * 256 * 4]; bool waterMaskSent = false;
// Fuegos del mundo: posición, color y el WorldWater en que se registró por
// última vez (la hora de ese cuadro, en segundos).
struct WorldLight { float position[3], color[3], stamp; bool ripple; };
WorldLight worldLights[MaxWaterLights];
int worldLightCount = 0;
float worldWaterNow = 0.0f;
}
void WorldWaterLight(const float position[3], const float color[3], bool ripple) {
    // La misma luz vuelve en cada tick (y las llamas con un poco de temblor):
    // si ya está, se refresca.
    int slot = -1;
    for (int i = 0; i < worldLightCount; ++i) {
        const float* o = worldLights[i].position;
        if (std::fabs(o[0] - position[0]) < 20.0f && std::fabs(o[1] - position[1]) < 20.0f &&
            std::fabs(o[2] - position[2]) < 20.0f) { slot = i; break; }
    }
    if (slot < 0) {
        if (worldLightCount < MaxWaterLights) slot = worldLightCount++;
        else {
            slot = 0;
            for (int i = 1; i < worldLightCount; ++i)
                if (worldLights[i].stamp < worldLights[slot].stamp) slot = i;
        }
    }
    WorldLight& l = worldLights[slot];
    std::memcpy(l.position, position, sizeof(l.position));
    std::memcpy(l.color, color, sizeof(l.color));
    l.stamp = worldWaterNow;
    l.ripple = ripple;
}
void WorldWater(const unsigned char* mask, float time, const WaterLook& look, const float focus[2]) {
    waterLightCount = 0;
    waterShipCount = 0;
    if (!WaterEnabled() || !mask) return;
    BufferedDraw::Flush();
    if (!waterMaskSent || std::memcmp(waterMask, mask, sizeof(waterMask)) != 0) {
        std::memcpy(waterMask, mask, sizeof(waterMask));
        GfxDevice::WaterMask(waterMask);
        waterMaskSent = true;
    }
    // Mismo arreglo que Water(); [6] = 1 elige el agua de los mapas y lo que
    // sigue a los barcos lleva el color del agua y del cielo.
    // Las luces que no se refrescaron en 0.3 s se van (time vuelve a 0 cada hora).
    worldWaterNow = time;
    int lights = 0;
    for (int i = 0; i < worldLightCount; ++i) {
        const float age = time - worldLights[i].stamp;
        if (age >= 0.0f && age < 0.3f) worldLights[lights++] = worldLights[i];
    }
    worldLightCount = lights;
    float params[12 + MaxWaterLights * 8 + MaxWaterShips * 4 + 12] = {0.0f, time, look.sun[0], look.sun[1], look.sun[2], 0.0f, 1.0f, 0.0f, (float)lights};
    for (int i = 0; i < lights; ++i) {
        float* l = params + 12 + i * 8;
        const WorldLight& w = worldLights[i];
        l[0] = w.position[0]; l[1] = w.position[1]; l[2] = w.position[2]; l[3] = 1.0f;
        l[4] = w.color[0]; l[5] = w.color[1]; l[6] = w.color[2]; l[7] = w.ripple ? 2.0f : 0.0f;
    }
    float* tail = params + 12 + MaxWaterLights * 8 + MaxWaterShips * 4;
    tail[0] = look.tint[0]; tail[1] = look.tint[1]; tail[2] = look.tint[2]; tail[3] = look.redraw;
    tail[4] = look.sky[0]; tail[5] = look.sky[1]; tail[6] = look.sky[2]; tail[7] = look.waves;
    // Centro de la simulación de ondas (el héroe).
    tail[8] = focus[0]; tail[9] = focus[1];
    GfxDevice::Water(params);
}
namespace {
// Luces puntuales registradas por las ticks (ver DynamicLight en Gfx.h).
constexpr int MaxDynamicLights = 128;   // las que se guardan
constexpr int MaxSentLights = 64;       // las que van al shader (las más cercanas)
struct PointLight {
    float position[3], color[3], radius;
    double stamp; unsigned tick; bool small;
    const void* source; LightKind kind;     // dueño (SourceLight); nullptr: se la reconoce por posición
};
int smallLightScopes = 0;
PointLight pointLights[MaxDynamicLights];
int pointLightCount = 0;
unsigned lightTick = 0;
double Seconds() {
    using namespace std::chrono;
    static const auto start = steady_clock::now();
    return duration<double>(steady_clock::now() - start).count();
}
}
SmallLightScope::SmallLightScope() { ++smallLightScopes; }
SmallLightScope::~SmallLightScope() { --smallLightScopes; }
namespace {
void RegisterLight(const void* source, LightKind kind, const float position[3], const float light[3], float radius) {
    if (!SceneEffectsSupported() || radius <= 0.0f) return;
    // Algunos efectos suman colores de 2 o más a la grilla para que brille; por
    // píxel eso quema la imagen. Se baja entero y no canal por canal: cortado
    // por canal, el azul de Energy Ball (0.8, 1.6, 4) quedaba casi blanco.
    const bool small = smallLightScopes > 0;
    const float limit = small ? 1.0f : 1.2f;
    const float peak = std::max(light[0], std::max(light[1], light[2]));
    const float scale = peak > limit ? limit / peak : 1.0f;
    float color[3];
    for (int c = 0; c < 3; ++c) color[c] = light[c] * scale;
    const double now = Seconds();
    // La misma luz vuelve en cada tick (las llamas con temblor): si ya está,
    // se refresca y el color se acerca al nuevo en vez de saltar.
    for (int i = 0; i < pointLightCount; ++i) {
        PointLight& l = pointLights[i];
        if (l.source != source) continue;
        if (source ? l.kind == kind
                   : std::fabs(l.position[0] - position[0]) < 30.0f && std::fabs(l.position[1] - position[1]) < 30.0f) {
            const float k = now - l.stamp > 0.25 ? 1.0f : 0.35f;
            const float follow = source ? 1.0f : 0.5f;
            for (int c = 0; c < 3; ++c) {
                l.position[c] += (position[c] - l.position[c]) * follow;
                l.color[c] += (color[c] - l.color[c]) * k;
            }
            l.radius = radius;
            l.stamp = now;
            l.tick = lightTick;
            l.small = small;
            return;
        }
    }
    int slot = pointLightCount < MaxDynamicLights ? pointLightCount++ : -1;
    if (slot < 0) {
        slot = 0;
        for (int i = 1; i < pointLightCount; ++i)
            if (pointLights[i].stamp < pointLights[slot].stamp) slot = i;
    }
    PointLight& l = pointLights[slot];
    std::memcpy(l.position, position, sizeof(l.position));
    std::memcpy(l.color, color, sizeof(l.color));
    l.radius = radius;
    l.stamp = now;
    l.tick = lightTick;
    l.small = small;
    l.source = source;
    l.kind = kind;
}
}
void DynamicLight(const float position[3], const float light[3], float radius) {
    RegisterLight(nullptr, LightKind::BuffAura, position, light, radius);
}
void SourceLight(const void* source, LightKind kind, const float position[3], const float light[3], float radius) {
    if (source) RegisterLight(source, kind, position, light, radius);
}
void BeginLightTick() {
    ++lightTick;
    // Las del tick anterior quedan sólo para suavizar a las que vuelven en el
    // mismo lugar; no se dibujan.
    for (int i = 0; i < pointLightCount;)
        if (lightTick - pointLights[i].tick > 1) pointLights[i] = pointLights[--pointLightCount];
        else ++i;
}
void Lighting(const SceneLight& light) {
    if (!shadowScene) return;
    // [0] luces, [1] intensidad, [2] luz base, [3] claridad, [4] cáusticas, [5] tiempo,
    // [8] sombra del sol, [9] suavidad; desde [12], 8 floats por luz.
    float params[12 + MaxSentLights * 8] = {};
    params[1] = light.gain; params[2] = light.base; params[3] = light.brightness;
    params[4] = light.caustics; params[5] = light.time;
    params[8] = light.sunShadow; params[9] = light.shadowSoftness;
    int count = 0;
    if (light.dynamicLights) {
        const double now = Seconds();
        // Se van las que quedaron de cuando dejó de haber ticks.
        for (int i = 0; i < pointLightCount;)
            if (now - pointLights[i].stamp > 0.25) pointLights[i] = pointLights[--pointLightCount];
            else ++i;
        int order[MaxDynamicLights];
        // Sólo las del último tick: con las anteriores, una luz que avanza más
        // de lo que se reconoce como la misma (Power Wave, 60 por tick) dejaba
        // una fila de siete encendidas y quemaba la imagen a blanco.
        int live = 0;
        for (int i = 0; i < pointLightCount; ++i)
            if (pointLights[i].tick == lightTick) order[live++] = i;
        auto distance = [&](int i) {
            const float dx = pointLights[i].position[0] - light.focus[0], dy = pointLights[i].position[1] - light.focus[1];
            return dx * dx + dy * dy;
        };
        if (live > MaxSentLights)
            std::partial_sort(order, order + MaxSentLights, order + live,
                              [&](int a, int b) { return distance(a) < distance(b); });
        count = std::min(live, MaxSentLights);
        for (int n = 0; n < count; ++n) {
            const PointLight& l = pointLights[order[n]];
            float* p = params + 12 + n * 8;
            p[0] = l.position[0]; p[1] = l.position[1]; p[2] = l.position[2]; p[3] = l.radius * (l.small ? 1.0f : light.radius);
            p[4] = l.color[0]; p[5] = l.color[1]; p[6] = l.color[2];
        }
    }
    params[0] = (float)count;
    GfxDevice::Lighting(params);
}
void Sky(const SkyLook& sky) {
    if (!shadowScene) return;
    const float params[16] = {
        sky.horizon[0], sky.horizon[1], sky.horizon[2], sky.weight,
        sky.zenith[0], sky.zenith[1], sky.zenith[2], sky.clouds,
        sky.sunDirection[0], sky.sunDirection[1], sky.sunDirection[2], sky.rain,
        sky.sunColor[0], sky.sunColor[1], sky.sunColor[2], sky.time,
    };
    GfxDevice::Sky(params);
}
void PostEffects(const PostLook& look) {
    if (!SceneEffectsSupported()) return;
    const float params[12] = {
        look.underwater, look.time, look.wobble, look.aberration,
        look.tint[0], look.tint[1], look.tint[2], look.vignette,
        look.rays, look.bloom, look.bloomThreshold, 0.0f,
    };
    postEffectsPending = look.underwater > 0.0f || look.bloom > 0.0f;
    GfxDevice::PostEffects(params);
}
void SetShadowCasting(bool enabled) {
    if (!shadowScene) return;
    BufferedDraw::Flush();
    GfxDevice::ShadowCasting(enabled);
}
bool BeginFlatShadow(float strength) {
    if (!RenderBackend::IsWebGPU()) return false;
    float color[4];
    CurrentColor(color);
    PushAttrib(AttribEnable | AttribCurrent | AttribColorBuffer);
    Enable(Cap::Blend);
    BlendFunc(Factor::SrcAlpha, Factor::OneMinusSrcAlpha);
    Disable(Cap::AlphaTest);
    Enable(Cap::StencilTest);
    Color4f(0.0f, 0.0f, 0.0f, color[3] < 1.0f ? color[3] : strength);
    return true;
}
void EndFlatShadow() { PopAttrib(); }
void SetMapObjects(bool active) {
    BufferedDraw::Flush();
    GfxDevice::MapObjects(active);
}
void EndShadowScene() {
    if (!shadowScene) return;
    BufferedDraw::Flush();
    shadowScene = false;
    GfxDevice::ShadowScene(false, nullptr, 0.0f);
}
namespace { bool hdTextures = false; }
void SetHDTextures(bool enabled) { hdTextures = enabled; }
bool HDTextures() { return hdTextures; }
// Valores numéricos de OpenGL que trae el binario (p. ej. OpenJPG(..., 0x2601, 0x2901)).
TexValue TexValueFromLegacy(int value) {
    switch (value) {
    case 0x2601: return TexValue::Linear;               // GL_LINEAR
    case 0x2700: return TexValue::NearestMipmapNearest; // GL_NEAREST_MIPMAP_NEAREST
    case 0x2701: return TexValue::LinearMipmapNearest;  // GL_LINEAR_MIPMAP_NEAREST
    case 0x2702: return TexValue::NearestMipmapLinear;  // GL_NEAREST_MIPMAP_LINEAR
    case 0x2703: return TexValue::LinearMipmapLinear;   // GL_LINEAR_MIPMAP_LINEAR
    case 0x2901: return TexValue::Repeat;               // GL_REPEAT
    case 0x2900: return TexValue::Clamp;                // GL_CLAMP
    case 0x812F: return TexValue::ClampToEdge;          // GL_CLAMP_TO_EDGE
    default: return TexValue::Nearest;
    }
}
void TexBorderColor(const float rgba[4]) {
    BufferedDraw::Flush();TerrainDraw::InvalidateBoundTexture();
    GfxDevice::TexBorderColor(rgba);
}
void TexEnvMode(TexEnv mode) {
    auto& s = RenderState::Mutable();
    if (s.texEnv == mode) return;
    MaterialChange();s.texEnv = mode;
}
void SetUnpackAlignment(int alignment) { BufferedDraw::Flush();GfxDevice::SetUnpackAlignment(alignment); }
int UnpackAlignment() { return GfxDevice::UnpackAlignment(); }

void SetFogMode(FogMode mode) { auto& s = RenderState::Mutable();if (s.fogMode == mode) return;MaterialChange();s.fogMode = mode; }
void FogStart(float value) { auto& s = RenderState::Mutable();if (s.fogStart == value) return;MaterialChange();s.fogStart = value; }
void FogEnd(float value) { auto& s = RenderState::Mutable();if (s.fogEnd == value) return;MaterialChange();s.fogEnd = value; }
void FogDensity(float value) { auto& s = RenderState::Mutable();if (s.fogDensity == value) return;MaterialChange();s.fogDensity = value; }
void FogColor(const float rgba[4]) {
    auto& s = RenderState::Mutable();
    if (!std::memcmp(s.fogColor, rgba, sizeof(s.fogColor))) return;
    MaterialChange();std::memcpy(s.fogColor, rgba, sizeof(s.fogColor));
}

}
