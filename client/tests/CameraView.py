#!/usr/bin/env python3
"""Vistas de la cámara: la normal es la de siempre, bit por bit, y todas giran.

Compila src/render/CameraView.h, src/render/Camera3D.cpp y la MoveMainCamera de
producción con las cuentas de rotación reales. El terreno, las opciones, los avisos y la
primera persona son dobles.
"""
import argparse
from pathlib import Path
import re
import tempfile

from SceneObjectPointer import ROOT, build_and_run, function, read_source

# Lo que usan Camera3D.cpp y MoveMainCamera, sin la primera persona.  También lo usan
# tests/FirstPerson.py y tests/CameraTour.py.
SERVICES = r'''
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#ifndef _WIN32
#define __cdecl
using DWORD = std::uint32_t;
using BYTE = std::uint8_t;
#endif
using std::memcpy;
void Require(bool ok, const char* what) { if (!ok) { std::printf("FALLA: %s\n", what); std::exit(1); } }
unsigned s_random = 7;
int Random(int limit) { s_random = s_random * 1103515245u + 12345u; return (int)(s_random >> 16 & 0x7fff) % limit; }

struct OBJECT { char Head[16]; float Position[3], Angle[3]; BYTE CurrentAction; };
struct CHARACTER { OBJECT Object; char Dead; bool SafeZone; struct { short Type; } Helper; };
CHARACTER s_hero{}; char* Hero = reinterpret_cast<char*>(&s_hero);
CHARACTER* AsCharacter(char* p) { return reinterpret_cast<CHARACTER*>(p); }
OBJECT* AsObject(char* p) { return reinterpret_cast<OBJECT*>(p); }
void PlaceHero(float x, float y, float z, float facing = 0.0f)
{
    s_hero.Object.Position[0] = x; s_hero.Object.Position[1] = y; s_hero.Object.Position[2] = z;
    s_hero.Object.Angle[2] = facing;
}

int SceneFlag = 5;
float CameraFOV, CameraViewFar, CameraDistance, CameraDistanceTarget = 1000.0f, EarthQuake, WorldTime;
float CameraPosition[3], CameraAngle[3] = { 0.0f, 0.0f, -45.0f };
bool CameraTopViewEnabled;
float s_alpha = 1.0f;
float RenderInterpolation_Alpha() { return s_alpha; }
float FlatGround(float, float) { return 0.0f; }
float (*s_ground)(float, float) = FlatGround;
float RequestTerrainHeight(float x, float y)
{
    Require(x >= 0.0f && y >= 0.0f && x <= 25500.0f && y <= 25500.0f, "pregunta por el terreno fuera del mapa");
    return s_ground(x, y);
}
struct { int map; int GetCurrentMap() const { return map; } } gMapManager;
struct { bool wide = true, touch = false; bool IsWide() const { return wide; } bool IsTouchHud() const { return touch; }
         int GetHeight() const { return 960; } int UiXFromPixel(int pixel) const { return pixel / 2; } } gWindow;
enum { ANTILAG_INTERFACE };
bool inEvent = false;   // en un aviso del navegador, con el juego en pausa
int saves = 0;
struct
{
    int view = 0, zoom = 100;
    float scale = 1.5f;
    int GetCameraView() const { return view; }
    int GetCameraZoom() const { return zoom; }
    void SetCamera(int v, int z)
    {
        Require(!inEvent, "guarda Config.ini con el juego en pausa");
        view = v; zoom = z; ++saves;
    }
    float DrawDistanceScale() const { return scale; }
    int GetLookSpeed() const { return 5; }
    bool GetAntilag(int) const { return false; }
} gUserSettings;
namespace DrawDistance { constexpr float DetailRange = 3500.0f; float x, y, range; void Set(float atX, float atY, float r) { x = atX; y = atY; range = r; } }
float farGround;
float FarPlaneToGround(float z) { farGround = z; return 1.25f; }

enum class ClientTextId { CameraView, ViewNormal, ViewNear, ViewFar, ViewFirst, CameraRestored, MouseTurnsOn, MouseTurnsOff, TourAttacked };
struct { const char* Get(ClientTextId id) const {
    static const char* const texts[] = { "Vista: %s", "normal", "cerca", "lejos", "primera", "restaurada", "mouse", "sin mouse", "atacado" };
    return texts[(int)id]; } } gClientText;
char Notice[6 * 264];
int DAT_07e11d9c;
void UI_AddNotice(char* text, unsigned char) { if (DAT_07e11d9c < 6) std::snprintf(&Notice[264 * DAT_07e11d9c++], 264, "%s", text); }
namespace Platform
{
template <std::size_t N> void TextCopySecure(char (&out)[N], const char* text) { std::snprintf(out, N, "%s", text); }
template <std::size_t N> void TextFormatSecure(char (&out)[N], const char* format, const char* text) { std::snprintf(out, N, format, text); }
}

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
void Put(const Pose& p)
{
    memcpy(CameraPosition, p.position, sizeof(p.position));
    memcpy(CameraAngle, p.angle, sizeof(p.angle));
}
bool Same(const Pose& a, const Pose& b) { return std::memcmp(&a, &b, sizeof(a)) == 0; }
void Forward(float* out)
{
    const float yaw = CameraAngle[2] * 0.017453292f, down = (CameraAngle[0] + 90.0f) * 0.017453292f;
    out[0] = std::sin(yaw) * std::cos(down); out[1] = std::cos(yaw) * std::cos(down); out[2] = -std::sin(down);
}
'''

FIRST_PERSON = r'''
// La primera persona envuelve la cuenta (tests/FirstPerson.py).
int begun = 0, ended = 0, toggled = 0;
namespace FirstPerson
{
void BeginStep() { ++begun; }
void EndStep() { ++ended; }
bool Showing() { return false; }
float Weight() { return 0.0f; }
void ToggleMouse() { ++toggled; }
}
'''

# El paseo (tests/CameraTour.py): acá la cámara sigue al héroe.
TOUR = r'''
bool touring = false;
namespace CameraTour
{
bool Active() { return touring; }
bool Showing() { return touring; }
const float* Focus() { return AsObject(Hero)->Position; }
void Stop() { touring = false; }
void Step(float) {}
void LeaveMap() { touring = false; }
}
'''

MAIN = r'''
// La cámara del 0.97k con las medidas del DLL, sin las vistas.
void Reference(const float* hero, float yaw, float* position, float* angle)
{
    float in[3] = { 0.0f, -1000.0f, 0.0f }, out[3], matrix[3][4], flat[3] = { 0.0f, 0.0f, yaw };
    AngleMatrix(flat, matrix);
    VectorIRotate(in, matrix, out);
    position[0] = out[0] + hero[0];
    position[1] = out[1] + hero[1];
    position[2] = hero[2] + 1000.0f - 150.0f;
    angle[0] = EarthQuake - 48.5f; angle[1] = 0.0f; angle[2] = yaw;
}
void RequireReference(const char* what)
{
    float position[3], angle[3];
    Reference(s_hero.Object.Position, CameraAngle[2], position, angle);
    for (int axis = 0; axis < 3; ++axis)
        Require(Bits(CameraPosition[axis]) == Bits(position[axis]) && Bits(CameraAngle[axis]) == Bits(angle[axis]), what);
    Require(CameraFOV == 50.0f && CameraViewFar == 3750.0f && DrawDistance::range == 0.0f, what);
}

// De cero, con lo que hay guardado.
void Open(int view, int zoom, float yaw = -45.0f)
{
    gUserSettings.view = view; gUserSettings.zoom = zoom;
    gCamera3D = CCamera3D();
    CameraAngle[2] = yaw;
    MoveMainCamera();
}
int Percent(int view) { return (int)(CameraView::Zooms[view] * 100.0f + 0.5f); }

void SameAsBefore()
{
    Open(CameraView::Normal, 100);
    begun = ended = 0;
    for (int i = 0; i < 4096; ++i) {
        PlaceHero((i * 37 % 25600) + 0.25f, (i * 91 % 25600) + 0.75f, (i % 700) - 100.0f);
        EarthQuake = i % 5 ? 0.0f : (i % 11) * 0.1f;
        gMapManager.map = i % 11 == MAP_EXILE ? 0 : i % 11;
        const float yaw = CameraAngle[2] = i % 3 ? -45.0f : (float)(i % 720 - 360);
        MoveMainCamera();
        Require(begun == i + 1 && ended == i + 1, "la primera persona no envuelve la cuenta");
        Require(Bits(CameraAngle[2]) == Bits(yaw), "gira sola");
        RequireReference("la normal cambió");
        const Pose pose = Now3D();
        s_alpha = 0.5f; gCamera3D.ApplyTurn(); s_alpha = 1.0f;
        Require(Same(pose, Now3D()) && !gCamera3D.ShowsHorizon(), "la normal cambia al dibujar");
    }
    EarthQuake = 0.0f; gMapManager.map = 0;
}

// Dónde da el eje de la vista cuando pasa por la vertical del héroe, y a qué distancia.
struct Orbit { float aim, distance, down; };
Orbit Measure()
{
    const float* hero = s_hero.Object.Position;
    const float dx = CameraPosition[0] - hero[0], dy = CameraPosition[1] - hero[1], up = CameraPosition[2] - hero[2];
    const float back = std::sqrt(dx * dx + dy * dy), down = 90.0f + CameraAngle[0], yaw = CameraAngle[2] * 0.017453292f;
    Require(std::fabs(dx + std::sin(yaw) * back) < 0.6f && std::fabs(dy + std::cos(yaw) * back) < 0.6f, "el héroe no queda de frente");
    const float aim = up - back * std::tan(down * 0.017453292f);
    return { aim, std::sqrt(back * back + (up - aim) * (up - aim)), down };
}

// Cerca y lejos: sigue de frente al héroe, a esa distancia, y lo que queda en el
// centro va de debajo de los pies al pecho.
int Others()
{
    int distances = 0;
    PlaceHero(12345.0f, 6789.0f, 170.0f);
    float lastDistance = 0.0f, lastDown = 0.0f, lastAim = 1000.0f;
    for (int zoom = 40; zoom <= 170; ++zoom, ++distances) {
        Open(CameraView::Nearest(zoom / 100.0f), zoom);
        const Orbit orbit = Measure();
        Require(std::fabs(orbit.distance - 1335.2f * zoom / 100.0f) < 1.0f, "distancia");
        Require(orbit.aim > -36.0f && orbit.aim < 90.0f && orbit.aim <= lastAim + 0.05f, "punto de mira");
        Require(orbit.down > 30.0f && orbit.down < 55.0f && orbit.down > lastDown, "inclinación");
        Require(orbit.distance > lastDistance, "no crece");
        lastDistance = orbit.distance; lastDown = orbit.down; lastAim = orbit.aim;
    }
    return distances;
}

void Choosing()
{
    using namespace CameraView;
    const Offset none = At(1.0f);
    Require(Bits(none.back) == 0 && Bits(none.up) == 0 && Bits(none.pitch) == 0, "la normal suma algo");
    for (int view = 0; view < First; ++view) {
        Require(Nearest(Zooms[view]) == view, "Nearest");
        Require(Zooms[view] >= MinZoom && Zooms[view] <= MaxZoom, "fuera de la rueda");
    }
    Require(Next(Normal, true) == Near && Next(Near, true) == First && Next(First, true) == Far && Next(Far, true) == Normal, "vuelta de la Z");
    Require(Next(Normal, false) == Near && Next(Near, false) == Far && Next(Far, false) == Normal, "vuelta sin primera persona");
    float zoom = 1.0f;
    for (int i = 0; i < 40; ++i) { const float next = Wheel(zoom, 1); Require(next <= zoom && next >= MinZoom, "acercar"); zoom = next; }
    Require(zoom == MinZoom, "tope de cerca");
    bool passedNormal = false;
    for (int i = 0; i < 60; ++i) {
        const float next = Wheel(zoom, -1);
        Require(next <= MaxZoom && (next > zoom || next == MaxZoom), "alejar");
        zoom = next;
        passedNormal = passedNormal || Bits(zoom) == Bits(1.0f);
    }
    Require(zoom == MaxZoom && passedNormal, "la rueda no se detiene en la normal");
}

// En el navegador la rueda llega con el juego en pausa, y guardar también lo pausa: el
// aviso sólo la anota y la atiende el paso siguiente.
void Notches()
{
    Open(CameraView::First, 100);
    saves = 0;
    const auto turn = [](int notches, int steps) {
        inEvent = true; gCamera3D.WheelView(notches); inEvent = false;
        while (steps--) MoveMainCamera();
    };
    turn(1, 1);
    Require(gCamera3D.GetView() == CameraView::First && saves == 0, "acercar sale de la primera persona");
    turn(-1, 1);
    Require(gCamera3D.GetView() == CameraView::Near && saves == 1 && gUserSettings.view == CameraView::Near, "alejar no sale a la de cerca");
    turn(-3, 200);
    Require(saves == 2 && gUserSettings.zoom == 71, "no queda guardado lo que eligió la rueda");
    turn(0, 5);
    Require(saves == 2, "guarda sin que cambie nada");
}

// Un paso con las flechas apretadas, y los cuadros que se dibujan mientras tanto: cada uno
// mueve la cámara un poco, sin saltos, y el último es el del paso.  most: cuánto se puede
// mover entre cuadro y cuadro.
void TurnStep(float right, float below, float most, const char* what)
{
    const Pose last = Now3D();
    gCamera3D.TurnByKeys({ right, below });
    MoveMainCamera();
    const Pose step = Now3D();
    float before[3];
    memcpy(before, last.position, sizeof(before));
    for (float alpha : { 0.25f, 0.5f, 0.75f, 1.0f }) {
        // Lo que hace RenderInterpolation_Begin.
        for (int axis = 0; axis < 3; ++axis) CameraPosition[axis] = last.position[axis] + (step.position[axis] - last.position[axis]) * alpha;
        CameraAngle[0] = last.angle[0] + (step.angle[0] - last.angle[0]) * alpha;
        CameraAngle[2] = last.angle[2] + Shortest(last.angle[2], step.angle[2]) * alpha;
        s_alpha = alpha;
        gCamera3D.ApplyTurn();
        float moved = 0.0f;
        for (int axis = 0; axis < 3; ++axis) moved += (CameraPosition[axis] - before[axis]) * (CameraPosition[axis] - before[axis]);
        Require(std::sqrt(moved) <= most, what);
        Measure();
        memcpy(before, CameraPosition, sizeof(before));
        if (alpha == 1.0f)
            for (int axis = 0; axis < 3; ++axis)
                Require(std::fabs(CameraPosition[axis] - step.position[axis]) < 0.01f && std::fabs(CameraAngle[axis] - step.angle[axis]) < 0.001f, "el último cuadro no es el del paso");
    }
    s_alpha = 1.0f;
    Put(step);
}

// Las flechas, en las tres vistas de afuera: 120 grados por segundo y siempre a la misma
// distancia.  Arriba y abajo tienen tope, y el horizonte entra de a poco.
void Turning()
{
    PlaceHero(12345.0f, 6789.0f, 170.0f);
    for (int view = 0; view < CameraView::First; ++view) {
        Open(view, Percent(view));
        const Orbit start = Measure();
        const float distance = 1335.2f * CameraView::Zooms[view];
        const float rightX = std::cos(CameraAngle[2] * 0.017453292f), rightY = -std::sin(CameraAngle[2] * 0.017453292f);
        TurnStep(4.8f, 0.0f, distance * 0.03f, "gira a los saltos");
        float ahead[3];
        Forward(ahead);
        Require(ahead[0] * rightX + ahead[1] * rightY > 0.0f, "la flecha derecha no gira a la derecha");
        for (int i = 0; i < 24; ++i) TurnStep(4.8f, 0.0f, distance * 0.03f, "gira a los saltos");
        Require(std::fabs(Shortest(CameraAngle[2], -45.0f + 120.0f)) < 0.01f, "no gira 120 grados por segundo");
        const Orbit turned = Measure();
        Require(std::fabs(turned.distance - start.distance) < 0.5f && std::fabs(turned.down - start.down) < 0.001f && std::fabs(turned.aim - start.aim) < 0.5f, "girar la acerca o la inclina");
        Require(!gCamera3D.ShowsHorizon() && CameraViewFar == 3750.0f && DrawDistance::range == 0.0f, "girar cambia el alcance");

        // Hacia abajo.
        for (int i = 0; i < 60; ++i) TurnStep(0.0f, 2.88f, distance * 0.05f, "se inclina a los saltos");
        const Orbit above = Measure();
        Require(std::fabs(above.down - CameraView::MaxDown) < 0.01f && std::fabs(above.distance - distance) < 1.0f, "tope de abajo");
        Require(!gCamera3D.ShowsHorizon(), "desde arriba no hay horizonte");
        // Hacia el horizonte.
        float lastFar = CameraViewFar, lastWeight = 0.0f;
        for (int i = 0; i < 80; ++i) {
            TurnStep(0.0f, -2.88f, distance * 0.05f + 12.0f, "se inclina a los saltos");
            const Orbit orbit = Measure();
            Require(std::fabs(orbit.distance - distance) < 1.0f, "inclinar la acerca o la aleja");
            Require(gCamera3D.HorizonWeight() >= lastWeight && gCamera3D.HorizonWeight() - lastWeight < 0.5f, "el horizonte aparece de golpe");
            Require(std::fabs(CameraViewFar - lastFar) < 4000.0f, "el alcance salta");
            Require((DrawDistance::range > 0.0f) == (gCamera3D.StepHorizon() > 0.0f), "la distancia de dibujado");
            lastWeight = gCamera3D.HorizonWeight(); lastFar = CameraViewFar;
        }
        const Orbit low = Measure();
        Require(std::fabs(low.down - CameraView::MinDown) < 0.01f && low.aim > start.aim, "tope de arriba");
        Require(gCamera3D.HorizonWeight() == 1.0f && gCamera3D.ShowsHorizon(), "sin horizonte");
        Require(CameraViewFar == gCamera3D.HorizonRange() * 1.5f && std::fabs(gCamera3D.HorizonRange() * 0.85f - distance - CameraView::SeenBeyond) < 1.0f, "el héroe queda en la niebla");
        Require(std::fabs(Shortest(CameraAngle[2], 75.0f)) < 0.01f, "inclinar la gira");
        // Con la rueda no pasa de los topes.
        for (int notch : { -1, 1 }) {
            for (int i = 0; i < 30; ++i) gCamera3D.WheelView(notch);
            for (int i = 0; i < 60; ++i) { MoveMainCamera(); Require(Measure().down > CameraView::MinDown - 0.01f, "la rueda pasa el tope"); }
        }
    }
}

// El mouse se ve en el cuadro, sin esperar al paso, y no se pierde ni se repite.
void MouseTurning()
{
    PlaceHero(9000.0f, 9000.0f, 170.0f);
    Open(CameraView::Far, Percent(CameraView::Far));
    const Pose step = Now3D();
    gCamera3D.TurnByMouse({ 10.0f, -5.0f });
    s_alpha = 0.3f;
    gCamera3D.ApplyTurn();
    s_alpha = 1.0f;
    const Pose drawn = Now3D();
    Require(std::fabs(Shortest(step.angle[2], drawn.angle[2]) - 10.0f) < 0.001f && std::fabs(drawn.angle[0] - step.angle[0] + 5.0f) < 0.001f, "el mouse no se ve en el cuadro");
    Put(step);                                                             // Simulation_EndRender
    MoveMainCamera();
    for (int axis = 0; axis < 3; ++axis)
        Require(std::fabs(CameraPosition[axis] - drawn.position[axis]) < 0.01f && std::fabs(CameraAngle[axis] - drawn.angle[axis]) < 0.001f, "el paso no sigue a lo dibujado");
    const Pose after = Now3D();
    MoveMainCamera();
    gCamera3D.ApplyTurn();
    Require(Same(after, Now3D()), "el mouse se repite");
    // Arrastrar con el botón del medio: 0,1 grados por punto, con la pantalla de 480.
    gCamera3D.Drag(500, 500);
    gCamera3D.BeginDrag(400, 300); gCamera3D.Drag(500, 300); gCamera3D.Drag(500, 340); gCamera3D.EndDrag(); gCamera3D.Drag(900, 900);
    MoveMainCamera();
    Require(std::fabs(Shortest(after.angle[2], CameraAngle[2]) - 10.0f) < 0.001f && std::fabs(CameraAngle[0] - after.angle[0] - 4.0f) < 0.001f, "arrastrar");
    // La X.
    gCamera3D.ToggleMouse(); Require(gCamera3D.MouseTurns() && std::strcmp(Notice, "mouse") == 0, "la X no la enciende");
    gCamera3D.ToggleMouse(); Require(!gCamera3D.MouseTurns() && DAT_07e11d9c == 1 && std::strcmp(Notice, "sin mouse") == 0, "la X no la apaga, o los avisos se apilan");
    gWindow.touch = true; gCamera3D.ToggleMouse(); Require(!gCamera3D.MouseTurns(), "la X con la interfaz táctil"); gWindow.touch = false;
    gCamera3D.ToggleMouse(); gCamera3D.SetView(CameraView::First);
    Require(!gCamera3D.MouseTurns(), "la primera persona gira la de afuera");
    gCamera3D.ToggleMouse(); Require(toggled == 1, "la X en primera persona");
    gCamera3D.BeginDrag(0, 0); gCamera3D.Drag(100, 100); const float yaw = CameraAngle[2]; MoveMainCamera(); Require(CameraAngle[2] == yaw, "arrastra en primera persona");
    gCamera3D.SetView(CameraView::Near);
    Require(gCamera3D.MouseTurns(), "al salir de la primera persona se pierde la X");
    SceneFlag = 4; gCamera3D.LeaveMap(); SceneFlag = 5;
    Require(!gCamera3D.MouseTurns(), "queda encendida fuera del mapa");
    CameraAngle[2] = -45.0f; Open(CameraView::Normal, 100); RequireReference("fuera del mapa no se endereza");
}

// Elegir la normal, o F11, devuelve la de siempre: exacta, sin saltos y sin dar la vuelta
// larga.  Tocar una flecha la deja donde está.
int Returning()
{
    int most = 0;
    PlaceHero(9000.0f, 9000.0f, 170.0f);
    for (int round = 0; round < 300; ++round) {
        Open(round % 3, Percent(round % 3));
        for (int i = Random(60); i > 0; --i) TurnStep((float)(Random(3) - 1) * 4.8f, (float)(Random(3) - 1) * 2.88f, 200.0f, "salta");
        for (int i = Random(20); i > 0; --i) { gCamera3D.TurnByKeys({ 11.0f, 0.0f }); MoveMainCamera(); }
        if (round % 2) gCamera3D.Restore(); else gCamera3D.SetView(CameraView::Normal);
        int steps = 0;
        float left = std::fabs(Shortest(CameraAngle[2], -45.0f));
        for (; steps < 60; ++steps) {
            const float before = CameraAngle[2];
            TurnStep(0.0f, 0.0f, 160.0f, "vuelve de golpe");
            const float now = std::fabs(Shortest(CameraAngle[2], -45.0f));
            Require(now <= left + 0.001f && std::fabs(Shortest(before, CameraAngle[2])) < 12.01f, "vuelve por el lado largo");
            left = now;
            if (Bits(CameraAngle[2]) == Bits(-45.0f) && CameraPosition[2] == 170.0f + 850.0f) break;
        }
        Require(steps < 60, "no termina de volver");
        most = steps > most ? steps : most;
        for (int i = 0; i < 30; ++i) MoveMainCamera();
        RequireReference("la normal no queda igual");
        // Cortada a la mitad.
        for (int i = 0; i < 20; ++i) { gCamera3D.TurnByKeys({ 4.8f, 0.0f }); MoveMainCamera(); }
        gCamera3D.SetView(CameraView::Normal);
        MoveMainCamera(); MoveMainCamera();
        gCamera3D.TurnByKeys({ 4.8f, 0.0f });
        MoveMainCamera();
        const float stopped = CameraAngle[2];
        for (int i = 0; i < 20; ++i) MoveMainCamera();
        Require(CameraAngle[2] == stopped && stopped != -45.0f, "la flecha no corta la vuelta");
    }
    return most;
}

// Mirando hacia el horizonte la cámara baja: pasa por encima de lo que haya detrás del
// héroe, y sin inclinarla el terreno no la toca.
float Hills(float x, float y) { return 170.0f + 110.0f * std::sin(x * 0.0025f) * std::cos(y * 0.002f); }
float Slope(float x, float) { return x > 9300.0f ? 170.0f + (x - 9300.0f) * 0.8f : 170.0f; }
void OverGround()
{
    PlaceHero(9000.0f, 9000.0f, 170.0f);
    float highest = 0.0f;
    for (auto ground : { Hills, Slope }) {
        s_ground = ground;
        for (int view = 0; view < CameraView::First; ++view) {
            Open(view, Percent(view));
            const float flat = CameraPosition[2];
            for (int i = 0; i < 75; ++i) TurnStep(4.8f, 0.0f, 100.0f, "salta");
            Require(CameraPosition[2] == flat, "el terreno mueve la de siempre");
            for (int i = 0; i < 20; ++i) TurnStep(0.0f, -2.88f, 150.0f, "salta");
            const float low = 170.0f + 850.0f + CameraView::At(CameraView::Zooms[view], CameraView::Tilted(CameraView::Zooms[view], -90.0f)).up;
            for (int i = 0; i < 150; ++i) {
                TurnStep(4.8f, 0.0f, 150.0f, "sube de golpe");
                Require(CameraPosition[2] > ground(CameraPosition[0], CameraPosition[1]) + 119.0f, "queda debajo del terreno");
                Require(CameraPosition[2] > low - 0.01f, "baja más que el tope");
                highest = CameraPosition[2] - low > highest ? CameraPosition[2] - low : highest;
            }
        }
    }
    Require(highest > 100.0f, "no pasó por encima de nada");
    // En el borde del mapa.
    for (float x : { 150.0f, 25450.0f }) {
        PlaceHero(x, x, 170.0f);
        for (int i = 0; i < 80; ++i) TurnStep(4.8f, -2.88f, 1e9f, "");
    }
    s_ground = FlatGround;
}

int main()
{
    SameAsBefore();
    const int distances = Others();
    Choosing();
    Notches();
    Turning();
    MouseTurning();
    const int back = Returning();
    OverGround();
    std::printf("CameraView: normal idéntica en 4096 poses, %d distancias y vuelta de vistas; giro, inclinación, mouse y terreno OK, "
                "y vuelve a la de siempre en %d ms como mucho\n", distances, (back + 1) * 40);
}
'''


def plain(path):
    text = (ROOT / path).read_text(encoding="utf-8").replace("#pragma once", "")
    return re.sub(r'^#include "[^\n]*\n', "", text, flags=re.M)


def camera(first_person, tour=TOUR):
    """Camera3D.cpp y MoveMainCamera; lo demás: lo que usan de FirstPerson.h y CameraTour.h."""
    math = read_source("src/game/math/Math_LegacyTransforms.cpp")
    return (SERVICES + plain("src/render/CameraView.h") + plain("src/render/FirstPersonLook.h")
            + function(math, "AngleMatrix") + "\n" + function(math, "VectorIRotate") + "\n" + first_person + tour
            + plain("src/render/Camera3D.h") + plain("src/render/Camera3D.cpp")
            + function(read_source("src/render/Render_WorldHelpers.cpp"), "MoveMainCamera") + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="mu-camera-view-") as temp:
        print(build_and_run(Path(temp) / "current", camera(FIRST_PERSON) + MAIN, args), end="")


if __name__ == "__main__":
    main()
