#include "stdafx.h"
#include "render/Gfx.h"
#include "render/BufferedDraw.h"
#include "platform/ITimer.h"
#include "platform/Text.h"
#include "ui/HealthBar.h"
#include "render/FirstPerson.h"
#include "app/config/UserSettings.h"
#include "assets/data/ContentCatalog.h"
#include "game/entity/EntityView.h"
#include <algorithm>
#include <cmath>

namespace {
// Tiempos de la barra (ms): la vida baja, el tramo recién perdido espera y se va, y
// el destello no se repite antes de FlashGapMs aunque los golpes sean seguidos.
constexpr float LifeMs = 90.0f, TrailMs = 180.0f, FlashMs = 260.0f;
constexpr DWORD TrailHoldMs = 380, FlashGapMs = 700, PulseMs = 840, FullHoldMs = 3000;
}

CHealthBar gHealthBar;

void CHealthBar::Clear()
{
    m_Count = 0;
}

void CHealthBar::Remove(WORD index)
{
    for (int i = 0; i < m_Count; ++i)
        if (m_Entries[i].index == index) m_Entries[i].index = 0xFFFF;
}

bool CHealthBar::Receive(const BYTE* packet, int size)
{
    // Protocol.h del server: PMSG_HEALTH_BAR_SEND + count PMSG_HEALTH_BAR.
    if (!packet || size < (int)sizeof(Proto::PMSG_HEALTH_BAR_SEND)) return false;
    Proto::PMSG_HEALTH_BAR_SEND header;
    memcpy(&header, packet, sizeof(header));
    if (header.count > (size - sizeof(header)) / sizeof(Proto::PMSG_HEALTH_BAR)) return false;
    // Validar primero: no reservar una copia del viewport en el stack.
    Proto::PMSG_HEALTH_BAR entry;
    for (int i = 0; i < header.count; ++i) {
        memcpy(&entry, packet + sizeof(header) + i * sizeof(entry), sizeof(entry));
        if (entry.rateHP > 100) return false;
    }
    // Fase 5 (C2): el server ya no manda la foto completa cada segundo, sólo
    // las filas que cambiaron; se mezclan con las que ya hay.
    for (int i = 0; i < header.count; ++i) {
        memcpy(&entry, packet + sizeof(header) + i * sizeof(entry), sizeof(entry));
        const auto* old = Find(entry.index, entry.type);
        const bool healed = entry.rateHP == 100 && old && old->rateHP > 0 && old->rateHP < 100;
        Set(entry.index, entry.type, entry.rateHP);
        if (healed) m_Motion[old - m_Entries].fullAt = Platform::GetTimer().Ticks();
    }
    return true;
}

void CHealthBar::Set(WORD index, BYTE type, BYTE rateHP)
{
    if (index == 0xFFFF || rateHP > 100) return;
    int freeSlot = -1;
    for (int i = 0; i < m_Count; ++i) {
        if (m_Entries[i].index == index) {
            const Proto::PMSG_HEALTH_BAR old = m_Entries[i];
            if (old.type != type || rateHP > old.rateHP) {
                // Se curó, o es otro monstruo con la misma clave: sin animación.
                m_Motion[i] = { (float)rateHP, (float)rateHP, 0, 0, m_Motion[i].flashAt };
            } else if (rateHP < old.rateHP) {
                const DWORD now = Platform::GetTimer().Ticks();
                const Look look = LookOf(&m_Entries[i], false, now);
                const Motion& last = m_Motion[i];
                m_Motion[i] = { look.life, look.trail, now,
                    look.trail > look.life ? last.trailAt : now + TrailHoldMs,
                    now - last.flashAt >= FlashGapMs ? now : last.flashAt };
            } else {
                m_Motion[i].fullAt = 0;
            }
            m_Entries[i].type = type;
            m_Entries[i].rateHP = rateHP;
            return;
        }
        if (freeSlot < 0 && m_Entries[i].index == 0xFFFF) freeSlot = i;
    }
    if (freeSlot < 0) {
        if (m_Count >= (int)(sizeof(m_Entries) / sizeof(m_Entries[0]))) return;
        freeSlot = m_Count++;
    }
    m_Entries[freeSlot].index = index;
    m_Entries[freeSlot].type = type;
    m_Entries[freeSlot].rateHP = rateHP;
    m_Motion[freeSlot] = { (float)rateHP, (float)rateHP };
}

const Proto::PMSG_HEALTH_BAR* CHealthBar::Find(WORD index, BYTE type) const
{
    if (index == 0xFFFF) return nullptr;
    for (int i = 0; i < m_Count; ++i)
        if (m_Entries[i].index == index && m_Entries[i].type == type) return &m_Entries[i];
    return nullptr;
}

const Proto::PMSG_HEALTH_BAR* CHealthBar::FindEntity(const BYTE* entity) const
{
    const EntityView view(entity);
    if (!view.IsActive() || view.Kind() != EntityView::MonsterKind || view.MonsterIndex() == EntityView::SoccerBall)
        return nullptr;
    // Muerto (ReceiveDie / 0x9C marcan Dead) o en 0 %: la barra se va enseguida,
    // sin esperar a que termine la animación de muerte y se borre la entidad.
    if (AsCharacter(entity)->Dead) return nullptr;
    const Proto::PMSG_HEALTH_BAR* bar = Find(view.NetworkKey(), view.Kind());
    return (bar && bar->rateHP == 0) ? nullptr : bar;
}

namespace {
struct HealthBarLayout {
    static constexpr int Width = 70, Height = 6, LabelOffset = 10;   // el alto de la letra
    static constexpr float WorldOffset = 100.0f, EyesOffset = 30.0f;   // desde los ojos, 100 queda muy por encima
    static constexpr int TargetX = 220, TargetY = 10, TargetWidth = 200;
};

// ── DESVIACION: la barra del DLL eran dos rectángulos lisos. Esta va en bloques
//    (10 % de vida cada uno; 5 % en el panel de arriba) que pasan de verde a ámbar
//    y a rojo. Lo que el monstruo acaba de perder queda en blanco un momento, el
//    golpe la enciende y con poca vida late. Los dorados llevan marco de oro.
//    Todas las barras del cuadro salen en un solo lote de cuadriláteros. ──
constexpr int LowLife = 25, HalfLife = 60;

float Clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
float Mix(float a, float b, float t) { return a + (b - a) * t; }
// Medidas en píxeles enteros de la ventana: bloques iguales y bordes nítidos.
float Pixels(float v, float least) { return (std::max)(least, floorf(v + 0.5f)); }

struct Rgb { float r, g, b; };
constexpr Rgb Hex(unsigned v) { return { ((v >> 16) & 255) / 255.0f, ((v >> 8) & 255) / 255.0f, (v & 255) / 255.0f }; }
// Latido: más brillo sin cambiar de color. Golpe: hacia el blanco.
Rgb Lit(Rgb c, float pulse, float flash)
{
    const auto channel = [&](float v) { v = (std::min)(v * pulse, 1.0f); return Mix(v, 1.0f, flash); };
    return { channel(c.r), channel(c.g), channel(c.b) };
}

// Degradado de los bloques: cuatro colores de arriba abajo.
struct Fill { Rgb top, light, deep, bottom; };
constexpr Fill kHealthy = { Hex(0xD2FFD9), Hex(0x4FE07F), Hex(0x1FAE5A), Hex(0x0C6D38) };
constexpr Fill kHalf    = { Hex(0xFFF6C9), Hex(0xFFCB3D), Hex(0xEE9B0C), Hex(0x9C5A00) };
constexpr Fill kLow     = { Hex(0xFFD3C9), Hex(0xFF5B49), Hex(0xD81B2A), Hex(0x850B1C) };

// Los dorados del juego (nombres y pases de color) y los que marque el catálogo del server.
bool IsGolden(BYTE monster)
{
    if (monster == 43 || monster == 53 || monster == 54 || (monster >= 78 && monster <= 83)) return true;
    const CatalogMonster* custom = gContentCatalog.GetMonster(monster);
    return custom && custom->Golden;
}

// Mientras vive, lo que se dibuja es un único lote de cuadriláteros sin textura.
struct BarBatch {
    BarBatch() { EnableAlphaTest(true); GL_SetAlphaTest('\0'); BufferedDraw::Begin(BufferedDraw::Primitive::Quads); }
    ~BarBatch() { BufferedDraw::End(); Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f); GL_ResetState(); }
    BarBatch(const BarBatch&) = delete;
    BarBatch& operator=(const BarBatch&) = delete;
};

// Rectángulo en píxeles de la ventana (la altura crece hacia abajo), con un color
// arriba y otro abajo. Sólo dentro de un BarBatch.
void Box(float x0, float y0, float x1, float y1, Rgb top, Rgb bottom, float alpha)
{
    const float height = (float)gWindow.GetHeight();
    BufferedDraw::Color4f(top.r, top.g, top.b, alpha);
    BufferedDraw::Vertex2f(x0, height - y0);
    BufferedDraw::Color4f(bottom.r, bottom.g, bottom.b, alpha);
    BufferedDraw::Vertex2f(x0, height - y1);
    BufferedDraw::Vertex2f(x1, height - y1);
    BufferedDraw::Color4f(top.r, top.g, top.b, alpha);
    BufferedDraw::Vertex2f(x1, height - y0);
}
void Box(float x0, float y0, float x1, float y1, Rgb color, float alpha) { Box(x0, y0, x1, y1, color, color, alpha); }

// Centro, ancho y alto en coordenadas de 640x480; `scale` sigue a la cámara.
void DrawBar(float centerX, float centerY, float width, float height, int blocks, float scale, const CHealthBar::Look& look)
{
    const float ux = (float)Screen_ToGLX(1.0f) * scale, uy = (float)Screen_ToGLY(1.0f) * scale;
    const float gap = Pixels(ux, 1.0f), block = Pixels((width + 1.0f) * ux / blocks - gap, 2.0f), pitch = block + gap;
    const float span = pitch * blocks - gap, tall = Pixels(height * uy, 4.0f), edge = Pixels(1.3f * uy, 1.0f);
    const float x0 = floorf(centerX * (float)Screen_ToGLX(1.0f) - span * 0.5f + 0.5f), x1 = x0 + span;
    const float y0 = floorf(centerY * (float)Screen_ToGLY(1.0f) - tall * 0.5f + 0.5f), y1 = y0 + tall;
    const float left = x0 - edge, right = x1 + edge, top = y0 - edge, bottom = y1 + edge;

    // Sombra o, en los dorados, resplandor y marco.
    if (look.golden) {
        const Rgb gold = Hex(0xFFCF57), glow = Hex(0xFFBE3C);
        const float line = Pixels(0.9f * uy, 1.0f);
        for (int i = 3; i > 0; --i) {
            const float grow = line + i * uy;
            Box(left - grow, top - grow, right + grow, bottom + grow, glow, 0.13f);
        }
        Box(left - line, top - line, right + line, top, gold, 1.0f);
        Box(left - line, bottom, right + line, bottom + line, gold, 1.0f);
        Box(left - line, top, left, bottom, gold, 1.0f);
        Box(right, top, right + line, bottom, gold, 1.0f);
    } else {
        const Rgb black = { 0.0f, 0.0f, 0.0f };
        Box(left - uy, top + uy, right + uy, bottom + 2.0f * uy, black, 0.16f);
        Box(left, top + uy, right, bottom + uy, black, 0.24f);
    }

    // Caja oscura con las puntas comidas, y los bloques vacíos.
    const Rgb casing = look.golden ? Hex(0x1A0F00) : Hex(0x07090E);
    const float cut = look.golden ? 0.0f : Pixels(0.6f * uy, 1.0f), solid = blocks > 10 ? 0.92f : look.golden ? 0.88f : 0.8f;
    Box(left, top + cut, right, bottom - cut, casing, solid);
    if (cut > 0.0f) {
        Box(left + cut, top, right - cut, top + cut, casing, solid);
        Box(left + cut, bottom - cut, right - cut, bottom, casing, solid);
    }
    Box(x0, y0, x1, y1, Lit({ 0.6f, 0.6f, 0.6f }, 1.0f, look.flash), 0.28f);

    // La vida ocupa su parte del ancho; las ranuras se pintan encima, así un
    // bloque a medias se ve a medias.
    const float lifeX = (std::min)(x0 + pitch * blocks * look.life / 100.0f, x1);
    const float trailX = (std::min)(x0 + pitch * blocks * look.trail / 100.0f, x1);
    if (trailX > lifeX) Box(lifeX, y0, trailX, y1, { 1.0f, 1.0f, 1.0f }, 1.0f);
    const Fill& fill = look.rate <= LowLife ? kLow : look.rate <= HalfLife ? kHalf : kHealthy;
    const float light = y0 + tall * 0.24f, deep = y0 + tall * 0.62f;
    const Rgb a = Lit(fill.top, look.pulse, look.flash), b = Lit(fill.light, look.pulse, look.flash);
    const Rgb c = Lit(fill.deep, look.pulse, look.flash), d = Lit(fill.bottom, look.pulse, look.flash);
    Box(x0, y0, lifeX, light, a, b, 1.0f);
    Box(x0, light, lifeX, deep, b, c, 1.0f);
    Box(x0, deep, lifeX, y1, c, d, 1.0f);
    for (int i = 1; i < blocks; ++i) Box(x0 + pitch * i - gap, y0, x0 + pitch * i, y1, casing, 0.92f);
}

// Letra blanca con sombra, sin recuadro: se lee igual sobre la nieve y sobre el pasto.
// `anchor`: 0 = `x` es el borde izquierdo, 1 = el centro, 2 = el derecho.
void DrawShadowText(const char* text, int x, int y, eFontTypes font, int anchor)
{
    const DWORD savedBack = m_dwBackColor, savedText = m_dwTextColor;
    HGDIOBJ oldFont = gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(font));
    SIZE size = { 0, 0 };
    gFont.MeasureText(gFont.GetTextDC(), text, Platform::TextLength(text), &size);
    if (gWindow.GetWidth()) x -= (640 * size.cx / (int)gWindow.GetWidth()) * anchor / 2;
    EnableAlphaTest(true);
    Gfx::Color4f(1, 1, 1, 1);
    m_dwBackColor = 0;
    m_dwTextColor = 0xE0000000u;
    RenderText(x + 1, y + 1, text, 0, 0, 0);
    m_dwTextColor = 0xFFFFFFFFu;
    RenderText(x, y, text, 0, 0, 0);
    m_dwBackColor = savedBack;
    m_dwTextColor = savedText;
    gFont.SelectFont(gFont.GetTextDC(), oldFont);
    GL_ResetState();
}

} // namespace

CHealthBar::Look CHealthBar::LookOf(const Proto::PMSG_HEALTH_BAR* bar, bool golden, DWORD now) const
{
    const Motion& motion = m_Motion[bar - m_Entries];
    const float rate = (float)bar->rateHP, hit = (float)(now - motion.hitAt);
    Look look;
    look.rate = bar->rateHP;
    look.golden = golden;
    look.life = Mix(motion.life, rate, Clamp01(hit / LifeMs));
    // El tramo blanco espera y se va cada vez más despacio. Al ser exponencial, los
    // golpes seguidos no lo reinician: en una pelea larga no se acumula.
    const int wait = (int)(motion.trailAt - motion.hitAt);
    const float gone = hit - (float)(wait > 0 ? wait : 0);
    look.trail = gone <= 0.0f ? motion.trail : rate + (motion.trail - rate) * expf(-gone / TrailMs);
    if (look.trail < look.life + 0.5f) look.trail = look.life;
    const float flash = 1.0f - Clamp01((float)(now - motion.flashAt) / FlashMs);
    look.flash = 0.75f * flash * flash;
    if (rate <= LowLife) look.pulse = 1.35f - 0.35f * cosf(6.2831853f * (float)(now % PulseMs) / (float)PulseMs);
    return look;
}

// El monstruo apuntado en este cuadro: su panel sale después de las barras, así las
// de los que están al fondo no le pasan por encima.
static const BYTE* selectedEntity = nullptr;

// DESVIACION DLL HealthBar.cpp: HealthBarType=3, como Encoder/MainInfo.ini.
// IDA: Render_GameFrame (0x004BBFB0), después de RenderPartyHP (0x004BCA20).
void CHealthBar::DrawViewport() const
{
    DrawBars();
    if (selectedEntity) DrawPanel(selectedEntity);
    selectedEntity = nullptr;
}

void CHealthBar::DrawBars() const
{
    if (SceneFlag != 5 || gUserSettings.GetDeleteHealthBar() || !CharactersClient) return;
    const BYTE* base = (const BYTE*)(uintptr_t)CharactersClient;
    const float eyes = FirstPerson::Weight();
    const float offset = HealthBarLayout::WorldOffset + (HealthBarLayout::EyesOffset - HealthBarLayout::WorldOffset) * eyes;
    struct Shown { const BYTE* entity; const Proto::PMSG_HEALTH_BAR* bar; int x, y, width, height; float scale; };
    static Shown shown[EntityView::Capacity];
    const DWORD now = Platform::GetTimer().Ticks();
    int count = 0;
    for (int i = 0; i < EntityView::Capacity; ++i) {
        const BYTE* entity = base + i * EntityView::Stride;
        const auto* bar = FindEntity(entity);
        if (!bar) continue;
        // DESVIACION: la barra sale con el primer daño. El que se cura del todo
        // peleando la conserva un momento, para que no parpadee entre golpes.
        const DWORD fullAt = m_Motion[bar - m_Entries].fullAt;
        if (bar->rateHP == 100 && (!fullAt || now - fullAt > FullHoldMs)) continue;
        const EntityView view(entity);
        // Height es el mismo para el chico y para el gigante: con tan poco margen, cuenta el tamaño.
        const float grown = view.Scale() > 1.0f ? 1.0f + (view.Scale() - 1.0f) * eyes : 1.0f;
        float position[3] = { view.X(), view.Y(), view.Z() + view.Height() * grown + offset };
        int x, y;
        Camera_ProjectWorldToScreen(position, &x, &y);
        // DESVIACION: el tamaño sigue a la distancia de la cámara (el DLL lo
        // dejaba fijo y con la cámara lejos las barras quedaban enormes).
        // 100 unidades verticales miden ~31 px con la cámara normal.
        float above[3] = { position[0], position[1], position[2] + 100.0f };
        int ax, ay;
        Camera_ProjectWorldToScreen(above, &ax, &ay);
        const float span = sqrtf(float((ax - x) * (ax - x) + (ay - y) * (ay - y)));
        float scale = span / 31.0f;
        scale = scale < 0.4f ? 0.4f : scale > 1.0f ? 1.0f : scale;
        const int width = int(HealthBarLayout::Width * scale + 0.5f);
        const int height = int(HealthBarLayout::Height * scale + 0.5f) < 3 ? 3 : int(HealthBarLayout::Height * scale + 0.5f);
        shown[count++] = { entity, bar, x - width / 2, y, width, height, scale };
    }
    if (!count) return;

    // Con muchos monstruos juntos las barras se achican un poco para no tapar el
    // spot. El cambio es gradual: no laten cuando uno muere y otro nace.
    static float size = 1.0f;
    static DWORD sizeAt = 0;
    const float wanted = Mix(1.0f, 0.78f, Clamp01((count - 15) / 35.0f)), step = (std::min)((now - sizeAt) / 4000.0f, 1.0f);
    size = (std::max)(size - step, (std::min)(size + step, wanted));
    sizeAt = now;
    {
        BarBatch batch;
        for (int i = 0; i < count; ++i) {
            const Shown& s = shown[i];
            DrawBar(s.x + s.width * 0.5f, s.y + s.height * 0.5f, 68.0f, 7.4f, 10, s.scale * size,
                LookOf(s.bar, IsGolden(EntityView(s.entity).MonsterIndex()), now));
        }
    }
    for (int i = 0; i < count; ++i) {
        const Shown& s = shown[i];
        if (!(MouseX >= (DWORD)s.x && MouseX < (DWORD)(s.x + s.width) && MouseY >= (DWORD)s.y && MouseY < (DWORD)(s.y + s.height))) continue;
        char text[64];
        Platform::TextFormatSecure(text, "%.31s: %u%%", EntityView(s.entity).Name(), (unsigned int)s.bar->rateHP);
        DrawShadowText(text, s.x + s.width / 2, s.y - HealthBarLayout::LabelOffset - 1, FONT_NORMAL, 1);
    }
}

// IDA: RenderMonsterName (0x004CB6F0); DLL DrawPointingHealthBar (0x004CB7AD).
bool CHealthBar::DrawSelected(const BYTE* entity) const
{
    if (SceneFlag != 5 || gUserSettings.GetDeleteHealthBar()) return false;
    if (!FindEntity(entity)) return false;  // Sin extensión, conservar el nombre del binario.
    // Con la interfaz oculta (antilag) no se dibujan barras: el panel sale ahora.
    if (gUserSettings.GetAntilag(ANTILAG_INTERFACE)) DrawPanel(entity);
    else selectedEntity = entity;
    return true;
}

void CHealthBar::DrawPanel(const BYTE* entity) const
{
    const auto* bar = FindEntity(entity);
    if (!bar) return;
    const EntityView view(entity);
    const Look look = LookOf(bar, IsGolden(view.MonsterIndex()), Platform::GetTimer().Ticks());
    constexpr int left = HealthBarLayout::TargetX, right = left + HealthBarLayout::TargetWidth, y = HealthBarLayout::TargetY;
    {
        BarBatch batch;
        DrawBar((left + right) * 0.5f, y + 18.0f, (float)HealthBarLayout::TargetWidth, 9.0f, 20, 1.0f, look);
    }
    char text[64];
    Platform::TextFormatSecure(text, "%.31s", view.Name());
    DrawShadowText(text, left, y, FONT_BOLD, 0);
    Platform::TextFormatSecure(text, "%u%%", (unsigned int)bar->rateHP);
    DrawShadowText(text, right, y, FONT_BOLD, 2);
}
