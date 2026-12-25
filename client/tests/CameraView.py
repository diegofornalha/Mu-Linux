#!/usr/bin/env python3
"""Vistas de la cámara: la normal es la de siempre, bit por bit.

Compila src/render/CameraView.h, la MoveMainCamera y la CCamera3D de producción con las
cuentas de rotación reales. Los servicios del mapa y de las opciones son dobles.
"""
import argparse
from pathlib import Path
import tempfile

from SceneObjectPointer import ROOT, build_and_run, function, read_source

SERVICES = r'''
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifndef _WIN32
#define __cdecl
#endif
void Require(bool ok, const char* what) { if (!ok) { std::printf("FALLA: %s\n", what); std::exit(1); } }
char HeroMemory[64]; char* Hero = HeroMemory;
float CameraFOV, CameraViewFar, CameraDistance, CameraDistanceTarget = 1000.0f, EarthQuake, WorldTime;
float CameraPosition[3], CameraAngle[3];
bool CameraTopViewEnabled;
struct { int map; int GetCurrentMap() const { return map; } } gMapManager;
struct { float DrawDistanceScale() const { return 2.0f; } } gUserSettings;
namespace DrawDistance { void Set(float, float, float) {} }
// La primera persona envuelve la cuenta (tests/FirstPerson.py).
int begun = 0, ended = 0;
namespace FirstPerson { void BeginStep() { ++begun; } void EndStep() { ++ended; } }
float FarPlaneToGround(float) { return 1.25f; }
struct
{
    float zoom = 1.0f;
    int steps = 0;
    float GetFov() const { return 50.0f; }
    float GetPitch() const { return 48.5f; }
    float GetHeight() const { return 150.0f; }
    float GetViewFar() const { return 3000.0f; }
    bool IsEnabled() const { return false; }
    CameraView::Offset StepView() { ++steps; return CameraView::At(zoom); }
} gCamera3D;
'''

# La CCamera3D de verdad, aparte del doble que usa MoveMainCamera.
PRODUCTION = r'''
namespace Production
{
int SceneFlag = 5, saves = 0;
bool inEvent = false;   // en un aviso del navegador, con el juego en pausa
struct { bool IsTouchHud() const { return false; } } gWindow;
struct
{
    int view = CameraView::First, zoom = 100;
    int GetCameraView() const { return view; }
    int GetCameraZoom() const { return zoom; }
    void SetCamera(int v, int z)
    {
        Require(!inEvent, "la rueda guarda Config.ini con el juego en pausa");
        view = v; zoom = z; ++saves;
    }
} gUserSettings;
@CAMERA@
}
'''

MAIN = r'''
std::uint32_t Bits(float value) { std::uint32_t bits; std::memcpy(&bits, &value, 4); return bits; }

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

void SameAsBefore()
{
    for (int i = 0; i < 4096; ++i) {
        const float hero[3] = { (i * 37 % 25600) + 0.25f, (i * 91 % 25600) + 0.75f, (i % 700) - 100.0f };
        std::memcpy(Hero + 16, hero, sizeof(hero));
        const float yaw = i % 3 ? -45.0f : (float)(i % 720 - 360);
        EarthQuake = i % 5 ? 0.0f : (i % 11) * 0.1f;
        gMapManager.map = i % 11 == MAP_EXILE ? 0 : i % 11;
        gCamera3D.zoom = CameraView::Zooms[CameraView::Normal];
        CameraAngle[2] = yaw;
        gCamera3D.steps = 0;
        MoveMainCamera();
        Require(gCamera3D.steps == 1, "un paso de la vista por paso de la cámara");
        Require(begun == i + 1 && ended == i + 1, "la primera persona no envuelve la cuenta");
        float position[3], angle[3];
        Reference(hero, yaw, position, angle);
        for (int axis = 0; axis < 3; ++axis) {
            Require(Bits(CameraPosition[axis]) == Bits(position[axis]), "la normal cambió de lugar");
            Require(Bits(CameraAngle[axis]) == Bits(angle[axis]), "la normal cambió de ángulo");
        }
        Require(CameraFOV == 50.0f && CameraViewFar == 3750.0f, "la normal cambió de lente");
    }
}

// Cerca y lejos: sigue de frente al héroe, a esa distancia, y lo que queda en el
// centro va de debajo de los pies al pecho.
int Others()
{
    int distances = 0;
    const float hero[3] = { 12345.0f, 6789.0f, 170.0f };
    std::memcpy(Hero + 16, hero, sizeof(hero));
    EarthQuake = 0.0f;
    gMapManager.map = 0;
    float lastDistance = 0.0f, lastDown = 0.0f, lastAim = 1000.0f;
    for (float zoom = CameraView::MinZoom; zoom <= CameraView::MaxZoom + 0.001f; zoom += 0.01f) {
        gCamera3D.zoom = zoom;
        CameraAngle[2] = -45.0f;
        MoveMainCamera();
        const float dx = CameraPosition[0] - hero[0], dy = CameraPosition[1] - hero[1], up = CameraPosition[2] - hero[2];
        const float back = std::sqrt(dx * dx + dy * dy), down = 90.0f + CameraAngle[0];
        Require(std::fabs(dx + dy) < 0.05f * back + 0.01f || std::fabs(dx - dy) < 0.05f * back + 0.01f, "fuera del eje de la vista");
        // CameraAngle[0] = -48.5 es mirar 41.5 grados hacia abajo.
        const float tilt = down * 0.017453292f, aim = up - back * std::tan(tilt), distance = std::sqrt(back * back + (up - aim) * (up - aim));
        Require(std::fabs(distance - 1335.2f * zoom) < 1.0f, "distancia");
        Require(aim > -36.0f && aim < 90.0f && aim <= lastAim + 0.05f, "punto de mira");
        Require(down > 30.0f && down < 55.0f && down > lastDown, "inclinación");
        Require(distance > lastDistance, "no crece");
        lastDistance = distance; lastDown = down; lastAim = aim;
        ++distances;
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
    Production::CCamera3D camera;
    const auto& saved = Production::gUserSettings;
    const int& saves = Production::saves;
    const auto turn = [&](int notches, int steps) {
        Production::inEvent = true; camera.WheelView(notches); Production::inEvent = false;
        while (steps--) camera.StepView();
    };
    turn(1, 1);
    Require(camera.GetView() == CameraView::First && saves == 0, "acercar sale de la primera persona");
    turn(-1, 1);
    Require(camera.GetView() == CameraView::Near && saves == 1 && saved.view == CameraView::Near, "alejar no sale a la de cerca");
    turn(-3, 200);
    Require(saves == 2 && saved.zoom == 71, "no queda guardado lo que eligió la rueda");
    turn(0, 5);
    Require(saves == 2, "guarda sin que cambie nada");
}

int main()
{
    SameAsBefore();
    const int distances = Others();
    Choosing();
    Notches();
    std::printf("CameraView: normal idéntica en 4096 poses, %d distancias y vuelta de vistas OK\n", distances);
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    args = parser.parse_args()
    header = (ROOT / "src/render/CameraView.h").read_text(encoding="utf-8").replace("#pragma once", "")
    math = read_source("src/game/math/Math_LegacyTransforms.cpp")
    camera = (ROOT / "src/render/Camera3D.h").read_text(encoding="utf-8")
    camera = camera[camera.index("class CCamera3D"):camera.index("extern CCamera3D")]
    body = (ROOT / "src/render/Camera3D.cpp").read_text(encoding="utf-8")
    camera += body[body.index("void CCamera3D::LoadView()"):body.index("void CCamera3D::NextView()")]
    camera += body[body.index("void CCamera3D::WheelView("):]
    source = (header + SERVICES + function(math, "AngleMatrix") + "\n" + function(math, "VectorIRotate") + "\n"
              + function(read_source("src/render/Render_WorldHelpers.cpp"), "MoveMainCamera") + "\n"
              + PRODUCTION.replace("@CAMERA@", camera) + MAIN)
    with tempfile.TemporaryDirectory(prefix="mu-camera-view-") as temp:
        print(build_and_run(Path(temp) / "current", source, args), end="")


if __name__ == "__main__":
    main()
