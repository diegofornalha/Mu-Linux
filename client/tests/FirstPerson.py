#!/usr/bin/env python3
"""Primera persona: la cámara entra y sale de los ojos sin tocar la de siempre.

Compila src/render/FirstPerson.cpp y la MoveMainCamera de producción; el mapa, el
héroe, el mouse y el reloj son dobles.
"""
import argparse
from pathlib import Path
import re
import tempfile

from SceneObjectPointer import ROOT, build_and_run, function, read_source

SERVICES = r'''
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#ifndef _WIN32
#define __cdecl
#endif
using std::memcpy;
void Require(bool ok, const char* what) { if (!ok) { std::printf("FALLA: %s\n", what); std::exit(1); } }
unsigned s_random = 7;
int Random(int limit) { s_random = s_random * 1103515245u + 12345u; return (int)(s_random >> 16 & 0x7fff) % limit; }

struct OBJECT { char Head[16]; float Position[3], Angle[3]; };
struct CHARACTER { OBJECT Object; char Dead; bool SafeZone; struct { short Type; } Helper; };
CHARACTER s_hero{}; char* Hero = reinterpret_cast<char*>(&s_hero);
CHARACTER* AsCharacter(char* p) { return reinterpret_cast<CHARACTER*>(p); }
OBJECT* AsObject(char* p) { return reinterpret_cast<OBJECT*>(p); }

int SceneFlag = 5;
char MouseOnWindow = 0;
DWORD MouseX = 0, MouseY = 0;
float CameraFOV, CameraViewFar, CameraDistance, CameraDistanceTarget = 1000.0f, EarthQuake, WorldTime;
float CameraPosition[3], CameraAngle[3] = { 0.0f, 0.0f, -45.0f };
bool CameraTopViewEnabled;
float s_alpha = 1.0f;
float RenderInterpolation_Alpha() { return s_alpha; }
namespace DirectWalk { void Drift(float& x, float& y) { x = y = 0.0f; } }
struct { int map; int GetCurrentMap() const { return map; } } gMapManager;
enum { ANTILAG_INTERFACE };
struct { float DrawDistanceScale() const { return 1.0f; } int GetLookSpeed() const { return 5; }
         bool GetAntilag(int) const { return false; } } gUserSettings;
struct { bool wide = true; bool IsWide() const { return wide; } int GetHeight() const { return 960; } } gWindow;
int GetScreenWidth() { return 640; }
namespace DrawDistance { float range; void Set(float, float, float r) { range = r; } }
float FarPlaneToGround(float) { return 1.25f; }
bool PadControls_CursorAway(int&, int&) { return false; }
struct
{
    float zoom = 1.0f;
    bool first = false;
    float GetFov() const { return 50.0f; }
    float GetPitch() const { return 48.5f; }
    float GetHeight() const { return 150.0f; }
    float GetViewFar() const { return 3000.0f; }
    bool IsEnabled() const { return false; }
    bool FirstPersonChosen() const { return first; }
    CameraView::Offset StepView() { return CameraView::At(zoom); }
} gCamera3D;
enum { LeftKey = 0x25, RightKey = 0x27 };
#ifndef VK_LEFT
#define VK_LEFT LeftKey
#define VK_RIGHT RightKey
#endif
namespace Platform
{
struct IInput
{
    bool locked = false, refuses = false, wanted = false, left = false, right = false;
    int asked = 0;
    float x = 0, y = 0;
    void SetMouseLook(bool on) { wanted = on; if (on) { ++asked; locked = !refuses; } else locked = false; x = y = 0; }
    bool HasMouseLook() { return locked; }
    bool TakeMouseLook(float& outX, float& outY) { outX = x; outY = y; x = y = 0; return outX != 0 || outY != 0; }
    void LookStick(bool, float& outX, float& outY) { outX = outY = 0; }
    std::int16_t KeyState(int key) { return (key == VK_LEFT && left) || (key == VK_RIGHT && right) ? (std::int16_t)0x8000 : 0; }
};
IInput& GetInput() { static IInput input; return input; }
struct ITimer { DWORD now = 1000; DWORD Ticks() { return now; } };
ITimer& GetTimer() { static ITimer timer; return timer; }
}
'''

MAIN = r'''
std::uint32_t Bits(float value) { std::uint32_t bits; memcpy(&bits, &value, 4); return bits; }
struct Pose { float position[3], angle[3], fov, farPlane; };
Pose Now3D()
{
    Pose p;
    memcpy(p.position, CameraPosition, sizeof(p.position));
    memcpy(p.angle, CameraAngle, sizeof(p.angle));
    p.fov = CameraFOV; p.farPlane = CameraViewFar;
    return p;
}
bool Same(const Pose& a, const Pose& b) { return std::memcmp(&a, &b, sizeof(a)) == 0; }

Platform::IInput& input = Platform::GetInput();
void Step(bool uiOpen = false)
{
    Platform::GetTimer().now += 40;
    FirstPerson::TickInput(uiOpen);
    MoveMainCamera();
}
void PlaceHero(float x, float y, float z, float facing)
{
    s_hero.Object.Position[0] = x; s_hero.Object.Position[1] = y; s_hero.Object.Position[2] = z;
    s_hero.Object.Angle[2] = facing;
}
void Forward(float* out)
{
    const float yaw = CameraAngle[2] * 0.017453292f, down = (CameraAngle[0] + 90.0f) * 0.017453292f;
    out[0] = std::sin(yaw) * std::cos(down); out[1] = std::cos(yaw) * std::cos(down); out[2] = -std::sin(down);
}

// Sin elegirla no cambia nada; entrar y salir desde cualquier vista vuelve a la misma
// cámara, bit por bit, y ningún paso es un salto (más de 400 no se interpola).
int EnterAndLeave()
{
    int rounds = 0;
    for (int round = 0; round < 300; ++round, ++rounds) {
        gCamera3D.zoom = CameraView::Zooms[round % 3];
        gCamera3D.first = false;
        CameraAngle[2] = round % 7 == 6 ? 30.0f : -45.0f;
        const float facing = 45.0f * Random(8);
        PlaceHero(5000.0f + Random(9000), 5000.0f + Random(9000), 100.0f + Random(300), facing);
        s_hero.Helper.Type = round % 5 == 4 ? 818 : 0;
        Step(); Step();
        Require(!FirstPerson::Showing() && FirstPerson::Weight() == 0.0f && !FirstPerson::Aiming(), "se metió sola");
        const Pose outside = Now3D();
        Step();
        Require(Same(outside, Now3D()), "la de siempre se mueve sola");

        gCamera3D.first = true;
        Pose last = Now3D();
        float weight = 0.0f;
        int steps = 0;
        while (FirstPerson::Weight() < 1.0f) {
            Step();
            const Pose p = Now3D();
            float moved = 0.0f;
            for (int axis = 0; axis < 3; ++axis) moved += (p.position[axis] - last.position[axis]) * (p.position[axis] - last.position[axis]);
            Require(moved < 380.0f * 380.0f, "un paso demasiado largo");
            Require(std::fabs(FirstPersonLook::Shortest(last.angle[2], p.angle[2])) < 40.0f, "gira por el lado largo");
            Require(FirstPerson::Weight() > weight, "no avanza");
            weight = FirstPerson::Weight();
            last = p;
            Require(++steps <= FirstPersonLook::Steps, "no llega");
        }
        Require(steps == FirstPersonLook::Steps && FirstPerson::Inside(), "llega antes o después");
        const float eye = s_hero.Helper.Type ? 200.0f : 150.0f;
        Require(std::fabs(CameraPosition[0] - s_hero.Object.Position[0]) < 0.01f && std::fabs(CameraPosition[1] - s_hero.Object.Position[1]) < 0.01f
             && std::fabs(CameraPosition[2] - s_hero.Object.Position[2] - eye) < 0.01f, "no está en los ojos");
        Require(CameraFOV == 60.0f && CameraViewFar == 3000.0f && DrawDistance::range > 2500.0f, "lente o alcance");
        // Mira hacia donde miraba el héroe, y caminar "hacia arriba" va para ahí.
        const WalkDirection::Step ahead = WalkDirection::Neighbor(facing);
        float forward[3];
        Forward(forward);
        const float length = std::sqrt((float)(ahead.x * ahead.x + ahead.y * ahead.y));
        Require((forward[0] * ahead.x + forward[1] * ahead.y) / length > 0.98f, "mira hacia otro lado");
        Require(WalkDirection::Neighbor(WalkDirection::OnScreen(0.0f, -1.0f, FirstPerson::ControlYaw())) == ahead, "la W va hacia otro lado");
        for (int i = 0; i < 5; ++i) { input.x = (float)(Random(400) - 200); input.y = (float)(Random(200) - 100); Step(); }

        gCamera3D.first = false;
        Step();
        Require(Bits(FirstPerson::ControlYaw()) == Bits(outside.angle[2]), "saliendo, camina con la cámara");
        for (int i = 0; i < FirstPersonLook::Steps; ++i) Step();
        Require(!FirstPerson::Showing(), "no termina de salir");
        Require(Same(outside, Now3D()), "la de siempre no quedó igual");
    }
    s_hero.Helper.Type = 0;
    return rounds;
}

void Enter()
{
    gCamera3D.first = true;
    for (int i = 0; i <= FirstPersonLook::Steps; ++i) Step();
    Require(FirstPerson::Weight() == 1.0f, "no entró");
}
void Leave()
{
    gCamera3D.first = false;
    for (int i = 0; i <= FirstPersonLook::Steps + 1; ++i) Step();
    Require(!FirstPerson::Showing(), "no salió");
}

void Looking()
{
    CameraAngle[2] = -45.0f;
    PlaceHero(9000.0f, 9000.0f, 170.0f, 0.0f);
    Enter();
    float before[3], after[3];
    Forward(before);
    const float rightX = std::cos(CameraAngle[2] * 0.017453292f), rightY = -std::sin(CameraAngle[2] * 0.017453292f);
    // El giro se ve en el cuadro, sin esperar al paso, y no se pierde ni se repite.
    const Pose step = Now3D();
    input.x = 100.0f;
    FirstPerson::ApplyLook();
    Forward(after);
    Require(after[0] * rightX + after[1] * rightY > 0.1f, "el mouse a la derecha no gira a la derecha");
    const float drawn = CameraAngle[2];
    CameraAngle[0] = step.angle[0]; CameraAngle[2] = step.angle[2];     // Simulation_EndRender
    Step();
    Require(std::fabs(FirstPersonLook::Shortest(drawn, CameraAngle[2])) < 0.001f, "el paso no sigue a lo dibujado");
    // 0,04 grados por punto y velocidad, con la pantalla de 480.
    Require(std::fabs(FirstPersonLook::Shortest(step.angle[2], drawn) - 100.0f * 0.2f * 0.5f) < 0.001f, "cuánto gira");
    // Arriba y abajo tienen tope.
    input.y = 10000.0f; Step(); Forward(after);
    Require(after[2] < -0.9f && after[2] > -0.999f, "tope de abajo");
    input.y = -20000.0f; Step(); Forward(after);
    Require(after[2] > 0.8f && after[2] < 0.95f, "tope de arriba");
    // Las flechas: 120 grados por segundo, parejos entre paso y paso.
    const float start = CameraAngle[2];
    input.right = true;
    float turned = 0.0f, lastYaw = start;
    for (int i = 0; i < 25; ++i) {
        Step();
        const Pose pose = Now3D();
        for (float alpha : { 0.25f, 0.5f, 0.75f, 1.0f }) {
            s_alpha = alpha;
            FirstPerson::ApplyLook();
            const float moved = FirstPersonLook::Shortest(lastYaw, CameraAngle[2]);
            Require(std::fabs(moved - 1.2f) < 0.01f, "el giro de las flechas salta");
            turned += moved;
            lastYaw = CameraAngle[2];
        }
        s_alpha = 1.0f;
        memcpy(CameraAngle, pose.angle, sizeof(CameraAngle));
    }
    Require(std::fabs(turned - 120.0f) < 0.1f, "las flechas no giran 120 grados por segundo");
    input.right = false;
    Leave();
}

void Interruptions()
{
    CameraAngle[2] = -45.0f;
    PlaceHero(9000.0f, 9000.0f, 170.0f, 90.0f);
    Enter();
    // Otro mapa, o un teletransporte: sin recorrido.
    gMapManager.map = 1; PlaceHero(3000.0f, 3000.0f, 50.0f, 90.0f); Step();
    Require(FirstPerson::Weight() == 1.0f && std::fabs(CameraPosition[0] - 3000.0f) < 0.01f, "otro mapa");
    PlaceHero(4000.0f, 3000.0f, 50.0f, 90.0f); Step();
    Require(std::fabs(CameraPosition[0] - 4000.0f) < 0.01f, "teletransporte");
    // Un escalón se sube de a poco.
    PlaceHero(4000.0f, 3000.0f, 150.0f, 90.0f); Step();
    Require(CameraPosition[2] > 201.0f && CameraPosition[2] < 260.0f, "el escalón salta");
    // Muerto sale, y al revivir vuelve.
    s_hero.Dead = 1;
    for (int i = 0; i < 12; ++i) Step();
    Require(!FirstPerson::Showing() && !input.locked, "muerto sigue adentro");
    s_hero.Dead = 0;
    for (int i = 0; i < 12; ++i) Step();
    Require(FirstPerson::Inside(), "revivido no vuelve");
    // F11 repone el giro de siempre estando adentro.
    CameraAngle[2] = -45.0f;
    gCamera3D.first = false;
    for (int i = 0; i < 12; ++i) Step();
    Require(Bits(CameraAngle[2]) == Bits(-45.0f), "F11 no repuso el giro");
    // Salir del mapa y volver a entrar.
    Enter();
    SceneFlag = 4; FirstPerson::TickInput(true);
    Require(!FirstPerson::Showing() && !input.locked && Bits(CameraAngle[2]) == Bits(-45.0f), "quedó en la lista de personajes");
    SceneFlag = 5;
    Leave();
    gMapManager.map = 0;
}

void Mouse()
{
    MouseX = 77; MouseY = 55;
    Enter();
    int x, y;
    FirstPerson::Crosshair(x, y);
    Require(x == 320 && y == 240, "la mira no está en el centro");
    Require(FirstPerson::Aiming() && MouseX == 320 && MouseY == 240, "el cursor no está en la mira");
    Require(!FirstPerson::TakesClick(), "se come un golpe");
    // Una ventana devuelve el cursor donde estaba, y al cerrarla vuelve a mirar.
    Step(true);
    Require(!FirstPerson::Aiming() && !input.locked && MouseX == 77 && MouseY == 55, "la ventana no soltó el cursor");
    Require(!FirstPerson::TakesClick() && !FirstPerson::WaitsClick(), "se come un click de la ventana");
    MouseX = 100;
    Step(); Step();
    Require(FirstPerson::Aiming() && MouseX == 320, "no volvió a mirar");
    // Esc lo suelta: espera un click en el mundo, no sobre la barra.
    input.locked = false;
    Step();
    Require(!FirstPerson::Aiming() && FirstPerson::WaitsClick() && MouseX == 100, "Esc no soltó el cursor");
    for (int i = 0; i < 50; ++i) Step();
    Require(!input.locked, "lo volvió a tomar solo");
    MouseOnWindow = 1;
    Require(!FirstPerson::TakesClick(), "se come un click de la barra");
    MouseOnWindow = 0;
    Require(FirstPerson::TakesClick(), "el click no lo vuelve a tomar");
    Step();
    Require(FirstPerson::Aiming(), "no volvió a mirar con el click");
    // Un navegador que se niega: insiste un rato, y a la tercera deja jugar con el cursor.
    input.locked = false; input.refuses = true;
    Step();
    int taken = 0;
    for (int click = 0; click < 5; ++click) {
        taken += FirstPerson::TakesClick();
        for (int i = 0; i < 60; ++i) Step();
        Require(!FirstPerson::Aiming(), "mira sin tener el mouse");
    }
    Require(taken == 2 && !FirstPerson::WaitsClick(), "se queda comiéndose los clicks");
    input.refuses = false;
    Leave();
    Require(MouseX == 100 && !input.wanted, "no soltó el mouse al salir");
}

void Targets()
{
    using FirstPersonLook::TargetCost;
    // Con yaw 0 adelante es +y.
    Require(TargetCost(0, 1, 0) < TargetCost(0, 4, 0), "lejos antes que cerca");
    Require(TargetCost(0, 4, 0) < TargetCost(4, 0, 0) || TargetCost(4, 0, 0) < 0, "al costado antes que adelante");
    Require(TargetCost(0, -6, 0) < 0 && TargetCost(6, 0, 0) < 0, "ataca a quien no ve");
    Require(TargetCost(0, 9, 0) < TargetCost(0, -1, 0), "el de atrás antes que el de adelante");
    Require(TargetCost(0, -1, 0) >= 0, "no se defiende del que tiene atrás");
    Require(TargetCost(0, 1, 0) < TargetCost(0, 9, 0) * 0.4f, "el de la mira, lejos, le gana al que está encima");
    Require(TargetCost(1, 5, 0) > TargetCost(0, 5.2f, 0) * 0.4f, "la mira no pesa");
    // A la derecha con yaw 90 es +x... adelante.
    Require(TargetCost(5, 0, 90) < TargetCost(0, 5, 90) || TargetCost(0, 5, 90) < 0, "no gira con la vista");
}

// Lo que rodea al héroe no llena la pantalla de luz, y lo que nace en él y se va no es
// una pared pegada a los ojos.  De lejos, como siempre, y sin saltos en el medio.
void Effects()
{
    using FirstPersonLook::LightLimit;
    Require(LightLimit(0, true) == 0 && LightLimit(50, true) == 0, "una pared delante de los ojos");
    Require(LightLimit(0, false) > 0 && LightLimit(150, false) < 0.5f, "se pierde, o la pantalla queda en blanco");
    for (bool leaves : { false, true }) {
        Require(LightLimit(300, leaves) > 5.9f || leaves, "tapado de lejos");
        Require(LightLimit(700, leaves) > 5.9f, "tapado de lejos");
        for (float d = 0; d < 290; d += 10)
            Require(LightLimit(d + 10, leaves) >= LightLimit(d, leaves) && LightLimit(d + 10, leaves) - LightLimit(d, leaves) < 0.2f, "aparece de golpe");
    }
}

// Un brillo pegado a los ojos no tapa la vista; lejos, o si es chico, queda como siempre.
void Glows()
{
    using namespace FirstPersonLook;
    Require(GlowLeft(0, 256, 1) == 0 && GlowLeft(100, 256, 1) == 0, "un brillo tapa la vista");
    Require(GlowLeft(640, 256, 4) == 1 && GlowLeft(200, 64, 1) == 1 && GlowLeft(10, 0, 1) == 1, "uno lejano o chico pierde luz");
    Require(GlowLeft(300, 256, 1) > 0.25f, "la explosión del monstruo de al lado no se ve");
    for (float peak : { 0.5f, 1.0f, 4.0f })
        for (float d = 0; d < 800; d += 10) {
            const float now = GlowLeft(d, 256, peak) * peak, next = GlowLeft(d + 10, 256, peak) * peak;
            Require(next >= now && next - now < peak * 0.08f + 0.01f, "aparece de golpe");
            Require(d > 256 || now < 0.45f, "uno que brilla de más tapa la vista");
        }
    // De costado el rayo es el de siempre; de punta, los 30 brillos de 512 (uno cada 50)
    // dejan ver lo que hay alrededor.
    Require(BeamLeft(600, 0, 0, 0, 50, 0) == 1 && BeamLeft(0, 0, 0, 0, 50, 0) == 1, "de costado pierde luz");
    auto light = [](float degrees) {
        float sum = 0;
        for (int n = 0; n < 30; ++n) {
            const float ahead = 90.0f + 50.0f * n;
            if (ahead * std::tan(degrees * 0.017453292f) < 512 * 0.3f)
                sum += GlowLeft(std::sqrt(ahead * ahead + 50 * 50), 512, 1) * BeamLeft(0, 840, -50, 0, 50, 0);
        }
        return sum;
    };
    Require(light(1) > 2, "el rayo se pierde");
    Require(light(20) < 0.2f, "el rayo tapa la vista");
}

int main()
{
    const int rounds = EnterAndLeave();
    Looking();
    Interruptions();
    Mouse();
    Targets();
    Effects();
    Glows();
    std::printf("FirstPerson: %d entradas y salidas con la cámara de siempre intacta, vista, mouse, objetivos y efectos OK\n", rounds);
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    args = parser.parse_args()

    def plain(path):
        text = (ROOT / path).read_text(encoding="utf-8").replace("#pragma once", "")
        return re.sub(r'^#include "[^\n]*\n', "", text, flags=re.M)

    math = read_source("src/game/math/Math_LegacyTransforms.cpp")
    source = ("#include <cstdint>\n#ifndef _WIN32\nusing DWORD = std::uint32_t;\nusing BYTE = std::uint8_t;\n#endif\n"
              + plain("src/render/CameraView.h") + plain("src/game/core/WalkDirection.h") + SERVICES
              + plain("src/render/FirstPerson.h") + plain("src/render/FirstPersonLook.h") + plain("src/render/FirstPerson.cpp")
              + function(math, "AngleMatrix") + "\n" + function(math, "VectorIRotate") + "\n"
              + function(read_source("src/render/Render_WorldHelpers.cpp"), "MoveMainCamera") + "\n" + MAIN)
    with tempfile.TemporaryDirectory(prefix="mu-first-person-") as temp:
        print(build_and_run(Path(temp) / "current", source, args), end="")


if __name__ == "__main__":
    main()
