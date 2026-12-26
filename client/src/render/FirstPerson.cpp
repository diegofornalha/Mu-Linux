#include "stdafx.h"
#include "render/FirstPerson.h"
#include "render/FirstPersonLook.h"
#include "render/Camera3D.h"
#include "render/CameraTour.h"
#include "render/DrawDistance.h"
#include "app/config/UserSettings.h"
#include "app/core/Window.h"
#include "assets/text/ClientText.h"
#include "game/core/DirectWalk.h"
#include "game/core/MapManager.h"
#include "game/core/RenderInterpolation.h"
#include "platform/IInput.h"
#include "platform/ITimer.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"

using namespace FirstPersonLook;

namespace
{
struct
{
    int   map = -1;
    bool  entering = false;          // hacia los ojos, o en ellos
    float step = 0.0f;               // recorrido hacia los ojos, 0..1
    float before = 0.0f, now = 0.0f; // peso de los ojos en el paso anterior y en éste
    Look  look;
    Look  turning;                   // lo que giraron las teclas en este paso
    float eye[3] = {};
    float outsidePitch = 0.0f, outsideYaw = 0.0f;   // la cámara de siempre
    float yaw = 0.0f;                // el CameraAngle[2] que dejó EndStep
} s_view;

// El mouse, acá o girando la cámara de afuera.  Lo pide el juego y lo puede soltar el
// jugador (Esc en el navegador).
struct
{
    enum { Free, Asking, Held, Released } state = Free;
    DWORD since = 0, asked = 0;
    int   refused = 0;               // veces seguidas que no se pudo retener
    int   cursorX = 0, cursorY = 0;  // dónde estaba el cursor
} s_mouse;

// Después de un Esc el navegador no lo vuelve a dar hasta pasado un momento.
constexpr DWORD AskAgainMs = 400, GiveUpMs = 2000;
constexpr int   MaxRefused = 2;

DWORD Now() { return Platform::GetTimer().Ticks(); }

bool Possible()
{
    return SceneFlag == 5 && Hero && AsCharacter(Hero)->Dead == 0 && !CameraTopViewEnabled
        && gCamera3D.FirstPersonChosen();
}

float EyesAbove(const CHARACTER* character)
{
    const int helper = character->Helper.Type;
    const bool mounted = (helper == 818 || helper == 819) && !character->SafeZone;
    return mounted ? MountedEyeHeight : EyeHeight;
}

void EyeOf(const CHARACTER* hero, float* eye)
{
    eye[0] = hero->Object.Position[0];
    eye[1] = hero->Object.Position[1];
    eye[2] = hero->Object.Position[2] + EyesAbove(hero);
}

void TurnWithMouse()
{
    float x = 0.0f, y = 0.0f;
    if (!Platform::GetInput().TakeMouseLook(x, y)) return;
    const float degrees = MouseDegrees(gUserSettings.GetLookSpeed()) * 480.0f / (float)gWindow.GetHeight();
    if (gCamera3D.MouseTurns()) gCamera3D.TurnByMouse({ x * degrees, y * degrees });
    else s_view.look = Turned(s_view.look, x * degrees, y * degrees);
}

// Sostenida, o apretada y soltada desde la lectura anterior.
bool Key(int key)
{
    const int16_t state = Platform::GetInput().KeyState(key);
    return (state & 0x8000) != 0 || (state & 1) != 0;
}

// Dónde vuelve a aparecer el cursor cuando se lo suelte.
void KeepCursor()
{
    int x = (int)MouseX, y = (int)MouseY;
    PadControls_CursorAway(x, y);
    s_mouse.cursorX = x;
    s_mouse.cursorY = y;
}

void PinCursor()
{
    int x, y;
    FirstPerson::Crosshair(x, y);
    MouseX = (DWORD)x;
    MouseY = (DWORD)y;
}

void Ask()
{
    if (s_mouse.state != s_mouse.Asking) s_mouse.since = Now();
    s_mouse.state = s_mouse.Asking;
    s_mouse.asked = Now();
    Platform::GetInput().SetMouseLook(true);
}

void Release(bool byPlayer)
{
    if (s_mouse.state == s_mouse.Held) {
        MouseX = (DWORD)s_mouse.cursorX;
        MouseY = (DWORD)s_mouse.cursorY;
    }
    s_mouse.state = byPlayer ? s_mouse.Released : s_mouse.Free;
    Platform::GetInput().SetMouseLook(false);
}

// Suelto, espera un click: en primera persona y de paseo.  Girando la de afuera, el
// cursor vuelve a ser el de siempre.
bool Waits() { return Possible() || CameraTour::Active(); }

// Lo soltó el jugador, o el navegador no lo da.
void Lose()
{
    Release(Waits());
    gCamera3D.StopMouse();
}
}

bool FirstPerson::Showing() { return s_view.now > 0.0f || s_view.before > 0.0f; }

float FirstPerson::Weight() { return Blend(s_view.before, s_view.now, RenderInterpolation_Alpha()); }

bool FirstPerson::Inside() { return Showing() && Weight() >= InsideBody; }

bool FirstPerson::HidesGlow(const void* owner, const float* position)
{
    if (!Inside()) return false;
    if (owner && owner == (const void*)Hero) return true;
    const float dx = position[0] - CameraPosition[0], dy = position[1] - CameraPosition[1], dz = position[2] - CameraPosition[2];
    return dx * dx + dy * dy + dz * dz < NearestGlow * NearestGlow;
}

float FirstPerson::LightLimit(const float* position, bool leaves)
{
    if (!Inside()) return 1000.0f;
    const float dx = position[0] - CameraPosition[0], dy = position[1] - CameraPosition[1];
    return FirstPersonLook::LightLimit(sqrtf(dx * dx + dy * dy), leaves);
}

float* FirstPerson::DimGlow(float* light, const float* position, float size)
{
    if (!Inside()) return light;
    const float dx = position[0] - CameraPosition[0], dy = position[1] - CameraPosition[1], dz = position[2] - CameraPosition[2];
    const float peak = fmaxf(light[0], fmaxf(light[1], light[2]));
    const float left = GlowLeft(sqrtf(dx * dx + dy * dy + dz * dz), size, peak);
    if (left >= 1.0f) return light;
    static float dimmed[3];
    for (int i = 0; i < 3; ++i) dimmed[i] = light[i] * left;
    return dimmed;
}

float FirstPerson::BeamLeft(const float* from, const float* step)
{
    if (!Inside()) return 1.0f;
    // El punto de la mitad: el rayo son 30 brillos.
    return FirstPersonLook::BeamLeft(from[0] + step[0] * 15.0f - CameraPosition[0], from[1] + step[1] * 15.0f - CameraPosition[1],
                                     from[2] + step[2] * 15.0f - CameraPosition[2], step[0], step[1], step[2]);
}

bool FirstPerson::PlaceOwnNumber(float* position)
{
    if (!Inside() || !Hero) return false;
    const float* hero = AsObject(Hero)->Position;
    if (fabsf(position[0] - hero[0]) > 40.0f || fabsf(position[1] - hero[1]) > 40.0f) return false;
    // Un poco por debajo de la mira, y sube igual que siempre.
    const float yaw = CameraAngle[2] * 0.017453292f, down = (CameraAngle[0] + 90.0f) * 0.017453292f;
    const float up = (position[2] - hero[2] - 100.0f) * 0.5f - 60.0f;
    position[0] = CameraPosition[0] + sinf(yaw) * (cosf(down) * 260.0f + sinf(down) * up);
    position[1] = CameraPosition[1] + cosf(yaw) * (cosf(down) * 260.0f + sinf(down) * up);
    position[2] = CameraPosition[2] - sinf(down) * 260.0f + cosf(down) * up;
    return true;
}

bool FirstPerson::Aiming() { return s_mouse.state == s_mouse.Held; }

// box: esquina y tres lados; box[11] es el alto.
void FirstPerson::RaiseBox(const CHARACTER* player, float* box)
{
    if (Showing()) box[11] = EyesAbove(player) + AboveEyes;
}

float FirstPerson::ControlYaw()
{
    return !Showing() ? gCamera3D.ControlYaw() : s_view.entering ? s_view.look.yaw : s_view.outsideYaw;
}

void FirstPerson::Crosshair(int& x, int& y)
{
    // El cuadro del mundo es el de PrepareCamera.
    const bool full = gWindow.IsWide() || gUserSettings.GetAntilag(ANTILAG_INTERFACE);
    x = gWindow.IsWide() ? 320 : GetScreenWidth() / 2;
    y = full ? 240 : 216;
    // De afuera el centro lo ocupa el héroe: apunta a lo que tiene adelante.
    if (gCamera3D.MouseTurns()) y = y * 7 / 12;
}

void FirstPerson::BeginStep()
{
    // El cambio de escena gira la cámara de siempre: vale lo que dejó.
    if (!Showing() || CameraAngle[2] != s_view.yaw) s_view.outsideYaw = CameraAngle[2];
    CameraAngle[2] = s_view.outsideYaw;
    if (gCamera3D.MouseTurns()) TurnWithMouse();
}

void FirstPerson::EndStep()
{
    s_view.outsidePitch = CameraAngle[0];
    s_view.outsideYaw = CameraAngle[2];      // girada en este paso (CCamera3D::StepView)
    s_view.before = s_view.now;
    const bool wanted = Possible();
    if (!wanted && !Showing()) { s_view.step = 0.0f; s_view.yaw = CameraAngle[2]; return; }

    const CHARACTER* hero = AsCharacter(Hero);
    float goal[3];
    EyeOf(hero, goal);
    const int map = (int)gMapManager.GetCurrentMap();
    const float dx = goal[0] - s_view.eye[0], dy = goal[1] - s_view.eye[1];
    if (!Showing()) {
        // Mira hacia donde miraba el héroe.
        s_view.look = { YawFacing(hero->Object.Angle[2]), StartDown };
        s_view.turning = {};
        memcpy(s_view.eye, goal, sizeof(goal));
    } else if (map != s_view.map || dx * dx + dy * dy > 300.0f * 300.0f) {
        // Otro mapa, o un salto dentro del mismo: sin recorrido.
        memcpy(s_view.eye, goal, sizeof(goal));
        s_view.step = wanted ? 1.0f : 0.0f;
        s_view.before = s_view.step;
    } else {
        // El héroe va de casilla en casilla y sube los escalones de golpe: la vista,
        // no.
        float driftX, driftY;
        DirectWalk::Drift(driftX, driftY);
        s_view.eye[0] += (dx - driftX) * FollowAlong;
        s_view.eye[1] += (dy - driftY) * FollowAlong;
        s_view.eye[2] += (goal[2] - s_view.eye[2]) * FollowUp;
    }
    s_view.map = map;
    s_view.entering = wanted;
    s_view.step += (wanted ? 1.0f : -1.0f) / Steps;
    if (s_view.step > 1.0f) s_view.step = 1.0f;
    if (s_view.step < 0.0f) s_view.step = 0.0f;
    s_view.now = Ease(s_view.step);

    TurnWithMouse();
    s_view.look = Turned(s_view.look, s_view.turning.yaw, s_view.turning.down);

    const float t = s_view.now;
    for (int axis = 0; axis < 3; ++axis) CameraPosition[axis] = Blend(CameraPosition[axis], s_view.eye[axis], t);
    CameraAngle[0] = Blend(s_view.outsidePitch, Pitch(s_view.look.down) + EarthQuake, t);
    CameraAngle[2] = BlendAngle(s_view.outsideYaw, s_view.look.yaw, t);
    CameraFOV = Blend(CameraFOV, Fov, t);
    // Hasta donde la niebla deja ver; lo que queda detrás no se dibuja.
    const float scale = gUserSettings.DrawDistanceScale();
    CameraViewFar = Blend(CameraViewFar, CameraView::HorizonRange(0.0f) * scale, t);
    if (t >= 1.0f) DrawDistance::Set(hero->Object.Position[0], hero->Object.Position[1], DrawDistance::DetailRange * scale);
    s_view.yaw = CameraAngle[2];
}

void FirstPerson::ApplyLook()
{
    TurnWithMouse();
    if (!Showing()) { gCamera3D.ApplyTurn(); return; }
    // Lo que giran las teclas se reparte en los cuadros del paso.
    const float rest = 1.0f - RenderInterpolation_Alpha(), weight = Weight();
    const Look look = Turned(s_view.look, -s_view.turning.yaw * rest, -s_view.turning.down * rest);
    const CCamera3D::Turn outside = gCamera3D.FrameTurn();
    CameraAngle[0] = Blend(s_view.outsidePitch + outside.below, Pitch(look.down) + EarthQuake, weight);
    CameraAngle[2] = BlendAngle(s_view.outsideYaw + outside.right, look.yaw, weight);
}

void FirstPerson::TickInput(bool uiOpen, bool keysBlocked)
{
    Platform::IInput& input = Platform::GetInput();
    const bool possible = Possible(), looks = possible || gCamera3D.MouseTurns();
    if (SceneFlag != 5) {
        if (Showing()) {
            // Salió del mapa: la próxima vez se entra de nuevo.
            CameraAngle[2] = s_view.outsideYaw;
            s_view = {};
        }
        gCamera3D.LeaveMap();
    }

    // Las flechas giran en cualquier vista; la palanca derecha, cuando no mueve el cursor.
    float stickX = 0.0f, stickY = 0.0f;
    input.LookStick(looks && !uiOpen, stickX, stickY);
    const float right = (float)(Key(VK_RIGHT) - Key(VK_LEFT)), below = (float)(Key(VK_DOWN) - Key(VK_UP));
    if (SceneFlag == 5 && !keysBlocked && !gWindow.IsTouchHud()) {
        if (right != 0.0f) stickX = right;
        if (below != 0.0f) stickY = below;
    }
    const float degrees = KeyDegrees(gUserSettings.GetLookSpeed()) * 0.04f;
    const Look turning = { stickX * degrees, stickY * degrees * 0.6f };
    s_view.turning = possible ? turning : Look{};
    if (!possible) gCamera3D.TurnByKeys({ turning.yaw, turning.down });

    const bool held = input.HasMouseLook();
    if (!looks || uiOpen) {
        if (s_mouse.state != s_mouse.Free || held) Release(false);
        s_mouse.refused = 0;
        return;
    }
    switch (s_mouse.state) {
    case s_mouse.Free:
        KeepCursor();
        Ask();
        break;
    case s_mouse.Asking:
        if (held) { s_mouse.state = s_mouse.Held; s_mouse.refused = 0; break; }
        if (Now() - s_mouse.since > GiveUpMs) { ++s_mouse.refused; Lose(); }
        else if (Now() - s_mouse.asked > AskAgainMs) Ask();
        break;
    case s_mouse.Held:
        if (!held) Lose();
        break;
    case s_mouse.Released:
        break;
    }
    if (Aiming()) PinCursor();
}

void FirstPerson::ToggleMouse()
{
    if (!Waits()) return;
    if (s_mouse.state == s_mouse.Held || s_mouse.state == s_mouse.Asking) { Lose(); return; }
    KeepCursor();
    Ask();
}

bool FirstPerson::WaitsClick()
{
    return s_mouse.state == s_mouse.Released && s_mouse.refused < MaxRefused && (Inside() || CameraTour::Active());
}

bool FirstPerson::TakesClick()
{
    if (s_mouse.state == s_mouse.Asking) return true;
    if (s_mouse.state != s_mouse.Released || MouseOnWindow || s_mouse.refused >= MaxRefused) return false;
    KeepCursor();
    Ask();
    return true;
}
