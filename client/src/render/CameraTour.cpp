#include "stdafx.h"
#include "render/CameraTour.h"
#include "render/Camera3D.h"
#include "render/FirstPersonLook.h"
#include "app/core/Window.h"
#include "assets/data/ContentCatalog.h"
#include "assets/text/ClientText.h"
#include "game/combat/SkillToggle.h"
#include "game/core/AutoWalk.h"
#include "game/core/DirectWalk.h"
#include "game/core/HeroVitals.h"
#include "game/core/MapManager.h"
#include "game/core/RenderInterpolation.h"
#include "game/event/LabyrinthEvent.h"
#include "platform/IInput.h"
#include "platform/Text.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"

namespace
{
// Lo que avanza en un paso, por la distancia de la cámara: en la vista de lejos, 15
// casillas por segundo.
constexpr float Speed = 41.4f, Hurry = 2.0f;
// Qué parte de lo que le falta alcanza en cada paso: a esa velocidad, y al alto del suelo.
constexpr float Gain = 0.25f, GainUp = 0.15f;
// Hasta dónde llega, antes del borde del mapa.
constexpr float MinAt = 800.0f, MaxAt = 24800.0f, MapEnd = 25500.0f;
// Desde más cerca vuelve deslizándose, y desde más lejos de golpe.  GlideStep: lo más que
// se mueve en un paso.
constexpr float GlideFrom = 3000.0f, GlideStep = 300.0f;
constexpr int   QuietTicks = 125;    // 5 s sin pelear

struct
{
    bool  active = false, returning = false;
    float point[3] = {}, before[3] = {};    // en este paso y en el anterior
    float velocity[2] = {};
    float wishX = 0.0f, wishY = 0.0f;
    float lift = 0.0f;                      // el héroe sobre el suelo: en Icarus vuela
    DWORD life = 0;                         // la mayor que tuvo desde que empezó
    float from[3] = {};                     // la vuelta: desde dónde, y cuánto lleva (0..1)
    float part = 0.0f, partStep = 0.0f;
} s_tour;

// El héroe en el tick anterior.
struct
{
    int   map = -1;
    float at[2] = {};
    DWORD life = 0, mostLife = 0;
    int   quiet = QuietTicks;               // ticks sin pelear, hasta QuietTicks
} s_last;

float Within(float at, float least, float most) { return at < least ? least : at > most ? most : at; }

// El promedio de alrededor: la cámara no copia cada escalón.
float Ground(float x, float y)
{
    constexpr float around[5][2] = { { 0, 0 }, { 200, 0 }, { -200, 0 }, { 0, 200 }, { 0, -200 } };
    float sum = 0.0f;
    for (const auto& side : around)
        sum += RequestTerrainHeight(Within(x + side[0], 0.0f, MapEnd), Within(y + side[1], 0.0f, MapEnd));
    return sum / 5.0f;
}

// Pelea, o le acaban de pegar.
bool Fights()
{
    // Si cambió la vida máxima, lo que le falta es de sacarse un equipo.
    const bool hurt = gHeroVitals.GetMax(VITAL_LIFE) == s_last.mostLife && gHeroVitals.GetCurrent(VITAL_LIFE) < s_last.life;
    return hurt || DirectWalk::IsAttack(AsCharacter(Hero)->Object.CurrentAction) || (int)Attacking != -1 || SkillToggle::IsActive();
}

// La poción de la Q le haría algo.
bool PotionHelps()
{
    const int slot = Item_FindQuickSlotByCategory(0);
    if (slot == -1) return false;
    const int type = ItemBehaviorType(*(const short*)(OffsetInventoryItems + slot * 0x44));
    if (type < 448 || type > 454) return false;
    const eHeroVital vital = type >= 452 ? VITAL_MANA : VITAL_LIFE;
    return (float)gHeroVitals.GetCurrent(vital) < (float)gHeroVitals.GetMax(vital) * 0.9f;
}

bool CanStart()
{
    return SceneFlag == 5 && Hero && AsCharacter(Hero)->Dead == 0 && !CameraTopViewEnabled && !gWindow.IsTouchHud()
        && gCamera3D.GetView() == CameraView::Far && !LabyrinthEvent::Active() && !HUD_HasWindow()
        && s_last.quiet >= QuietTicks && !Fights() && !PotionHelps();
}

void Start()
{
    gAutoWalk.Cancel();
    gCamera3D.BeginTour();
    const float* hero = AsObject(Hero)->Position;
    // Volviendo todavía, sigue desde donde iba.
    float from[3];
    memcpy(from, s_tour.returning ? s_tour.point : hero, sizeof(from));
    s_tour = {};
    s_tour.active = true;
    memcpy(s_tour.point, from, sizeof(from));
    memcpy(s_tour.before, from, sizeof(from));
    s_tour.lift = hero[2] - Ground(hero[0], hero[1]);
    s_tour.life = gHeroVitals.GetCurrent(VITAL_LIFE);
}

void End(bool atOnce)
{
    if (!s_tour.active) return;
    const float* hero = AsObject(Hero)->Position;
    const float away = hypotf(s_tour.point[0] - hero[0], s_tour.point[1] - hero[1]);
    s_tour.active = false;
    s_tour.returning = !atOnce && away <= GlideFrom;
    memcpy(s_tour.from, s_tour.point, sizeof(s_tour.from));
    s_tour.part = 0.0f;
    // A mitad de camino va una vez y media más rápido (FirstPersonLook::Ease).
    const float steps = ceilf(away * 1.5f / GlideStep);
    s_tour.partStep = 1.0f / (steps < 6.0f ? 6.0f : steps);
    gCamera3D.EndTour(!s_tour.returning);
}
}

bool CameraTour::Active() { return s_tour.active; }

bool CameraTour::Showing() { return s_tour.active || s_tour.returning; }

const float* CameraTour::Focus()
{
    if (!Showing()) return AsObject(Hero)->Position;
    static float point[3];
    const float alpha = RenderInterpolation_Alpha();
    for (int axis = 0; axis < 3; ++axis) point[axis] = FirstPersonLook::Blend(s_tour.before[axis], s_tour.point[axis], alpha);
    return point;
}

bool CameraTour::TakesKey() { return Active() || CanStart(); }

void CameraTour::Toggle()
{
    if (Active()) End(false);
    else if (CanStart()) Start();
    else return;
    PlayBuffer(25, 0, 0);
}

void CameraTour::Stop() { End(false); }

void CameraTour::GoTo(int x, int y)
{
    if (!Active()) return;
    s_tour.point[0] = Within(x * 100.0f + 50.0f, MinAt, MaxAt);
    s_tour.point[1] = Within(y * 100.0f + 50.0f, MinAt, MaxAt);
    s_tour.point[2] = Ground(s_tour.point[0], s_tour.point[1]) + s_tour.lift;
    s_tour.velocity[0] = s_tour.velocity[1] = 0.0f;
}

void CameraTour::TickInput(float x, float y)
{
    if (!Hero) return;
    const CHARACTER* hero = AsCharacter(Hero);
    const float* at = hero->Object.Position;
    const int map = (int)gMapManager.GetCurrentMap();
    const DWORD life = gHeroVitals.GetCurrent(VITAL_LIFE), most = gHeroVitals.GetMax(VITAL_LIFE);
    // Otro mapa, o un salto dentro del mismo.
    const bool jumped = map != s_last.map || hypotf(at[0] - s_last.at[0], at[1] - s_last.at[1]) > 300.0f;
    const bool dressed = most != s_last.mostLife;   // cambió de equipo
    if (Fights()) s_last.quiet = 0;
    else if (s_last.quiet < QuietTicks) ++s_last.quiet;
    s_last.map = map;
    s_last.at[0] = at[0];
    s_last.at[1] = at[1];
    s_last.life = life;
    s_last.mostLife = most;
    if (!Active()) return;

    if (life > s_tour.life || dressed) s_tour.life = life;
    if (jumped) {
        End(true);
    } else if (hero->Dead != 0) {
        End(false);
    } else if ((float)life < (float)s_tour.life - (float)most * 0.1f) {
        End(false);
        char text[96];
        Platform::TextCopySecure(text, gClientText.Get(ClientTextId::TourAttacked));
        UI_AddNotice(text, 1);
    } else {
        s_tour.wishX = x;
        s_tour.wishY = y;
    }
}

void CameraTour::Step(float zoom)
{
    if (!Showing()) return;
    float* point = s_tour.point;
    memcpy(s_tour.before, point, sizeof(s_tour.before));
    if (s_tour.returning) {
        // El último tramo ya se dibujó: desde acá, el héroe.
        if (s_tour.part >= 1.0f) { s_tour.returning = false; return; }
        s_tour.part = fminf(s_tour.part + s_tour.partStep, 1.0f);
        const float* hero = AsObject(Hero)->Position;
        for (int axis = 0; axis < 3; ++axis)
            point[axis] = FirstPersonLook::Blend(s_tour.from[axis], hero[axis], FirstPersonLook::Ease(s_tour.part));
        return;
    }
    const float yaw = CameraAngle[2] * 0.017453292f, ahead = -s_tour.wishY, right = s_tour.wishX;
    const float length = hypotf(ahead, right);
    float speed = Speed * zoom / (length > 1.0f ? length : 1.0f);
    if ((Platform::GetInput().KeyState(VK_SHIFT) & 0x8000) != 0) speed *= Hurry;
    const float wish[2] = { (sinf(yaw) * ahead + cosf(yaw) * right) * speed, (cosf(yaw) * ahead - sinf(yaw) * right) * speed };
    for (int axis = 0; axis < 2; ++axis) {
        float& velocity = s_tour.velocity[axis];
        velocity += (wish[axis] - velocity) * Gain;
        if (wish[axis] == 0.0f && fabsf(velocity) < 0.1f) velocity = 0.0f;
        // El héroe pudo estar más afuera: de ahí sólo se vuelve.
        const float to = point[axis] + velocity;
        point[axis] = Within(to, fminf(point[axis], MinAt), fmaxf(point[axis], MaxAt));
        if (point[axis] != to) velocity = 0.0f;
    }
    point[2] += (Ground(point[0], point[1]) + s_tour.lift - point[2]) * GainUp;
}

void CameraTour::LeaveMap()
{
    s_tour = {};
    s_last = {};
}

CameraTour::Surroundings::Surroundings() : m_Moved(Hero && Showing())
{
    if (!m_Moved) return;
    float* hero = AsObject(Hero)->Position;
    memcpy(m_Hero, hero, sizeof(m_Hero));
    memcpy(hero, Focus(), sizeof(m_Hero));
}

CameraTour::Surroundings::~Surroundings()
{
    if (m_Moved) memcpy(AsObject(Hero)->Position, m_Hero, sizeof(m_Hero));
}
