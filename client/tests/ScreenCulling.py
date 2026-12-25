#!/usr/bin/env python3
"""Lo que se ve no se recorta: objetos del mapa (LookAt) y bloques de terreno (BlockOnScreen).

Con la pantalla que arma la Camera_SetupFrustum de producción en 4000 poses, elige un punto que
se ve y prueba que el objeto o el bloque que lo contiene se dibuja; también el que está afuera
y echa su sombra adentro.  Y que ModelBounds_Radius llega a cada vértice de modelos al azar en
todos los cuadros de sus animaciones, y no de más.
"""
import argparse
from pathlib import Path
import re
import tempfile

from ObjectLayoutContract import record
from SceneObjectPointer import ROOT, build_and_run, function, read_source

SERVICES = r'''
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>
#ifndef _WIN32
#define __cdecl
using DWORD = std::uint32_t;
using BYTE = std::uint8_t;
#endif
using byte = unsigned char;
using std::memcpy;
using vec3_t = float[3];
using vec34_t = float[3][4];
void Require(bool ok, const char* what) { if (!ok) { std::printf("FALLA: %s\n", what); std::exit(1); } }
std::uint32_t s_random = 9;
float Random(float low, float high)
{
    s_random = s_random * 1664525u + 1013904223u;
    return low + (high - low) * (float)(s_random >> 8) / 16777216.0f;
}
#define Ff(x) (*(float*)&(x))
#define SQRT std::sqrt
constexpr float FloatZero = 0.0f;
int SceneFlag = 5, map = 0;
float CameraFOV, CameraViewFar, CameraPosition[3];
#define _DAT_083a42d4 CameraPosition[0]
#define _DAT_083a42d8 CameraPosition[1]
#define _DAT_083a42dc CameraPosition[2]
float view[12];
void GL_GetModelViewMatrix(unsigned int* out) { memcpy(out, view, sizeof(view)); }
void CreateFrustrum2D(float*) {}
struct { float aspect; bool IsWide() const { return true; } int GetHeight() const { return 1000; }
         int GetRealWidth() const { return (int)(aspect * 1000.0f); } } gWindow;
struct { int GetCurrentMap() const { return map; } } gMapManager;
struct { float DrawDistanceScale() const { return 1.0f; } } gUserSettings;
namespace FirstPerson { float weight; float Weight() { return weight; } }
float Camera_FogWeight() { return 1.0f; }
namespace Gfx { bool shadows; bool ShadowMaps() { return shadows; } }
namespace ShadowLight { constexpr float Radius = 1700.0f; }
float BackTerrainHeight[256 * 256];
'''

MODELS = r'''
namespace ResourceTables { std::size_t ModelCount() { return 4; } }
BMD models[4];
BMD* Models = models;
BMD* AsModel(BMD* m) { return m; }
'''

MAIN = r'''
struct Vertex { int bone; float at[3]; };
static ModelAnimationBone bones[6];
static ModelAnimationAction actions[3];
static ModelAnimationKeys keys[6][3];
static float places[6][3][8][3], turns[6][3][8][4], firsts[3][8][3];

float Length(const float* v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
void Direction(float* out)
{
    do for (int i = 0; i < 3; ++i) out[i] = Random(-1.0f, 1.0f); while (Length(out) > 1.0f || Length(out) < 0.01f);
    const float length = Length(out);
    for (int i = 0; i < 3; ++i) out[i] /= length;
}

// El radio contra la cuenta larga: cada vértice, en cada cuadro de cada acción.
void Bounds()
{
    for (int trial = 0; trial < 300; ++trial) {
        std::memset(bones, 0, sizeof(bones));
        std::memset(actions, 0, sizeof(actions));
        const int boneCount = 1 + trial % 6, actionCount = 1 + trial % 3;
        std::vector<Vertex> vertices;
        for (int a = 0; a < actionCount; ++a) {
            actions[a].FrameCount = (std::int16_t)(1 + (trial + a) % 8);
            actions[a].LockPositions = (std::uint8_t)((trial + a) % 4 == 0);
        }
        for (int b = 0; b < boneCount; ++b) {
            bones[b].Parent = (std::int16_t)(b ? (int)Random(-0.99f, (float)b) : -1);
            bones[b].Keys = keys[b];
            for (int a = 0; a < actionCount; ++a) {
                keys[b][a].Positions = &places[b][a][0][0];
                keys[b][a].Quaternions = &turns[b][a][0][0];
                for (int f = 0; f < actions[a].FrameCount; ++f) {
                    float axis[3];
                    Direction(axis);
                    const float half = Random(0.0f, 3.14f);
                    for (int i = 0; i < 3; ++i) {
                        places[b][a][f][i] = Random(-90.0f, 90.0f);
                        turns[b][a][f][i] = axis[i] * std::sin(half);
                    }
                    turns[b][a][f][3] = std::cos(half);
                }
            }
            float low[3] = { 9e9f, 9e9f, 9e9f }, high[3] = { -9e9f, -9e9f, -9e9f };
            for (int v = 0; v < 12; ++v) {
                Vertex vertex{ b, { Random(-60.0f, 60.0f), Random(-60.0f, 60.0f), Random(-60.0f, 60.0f) } };
                for (int i = 0; i < 3; ++i) { low[i] = (std::min)(low[i], vertex.at[i]); high[i] = (std::max)(high[i], vertex.at[i]); }
                vertices.push_back(vertex);
            }
            bones[b].BoundingBoxEnabled = 1;
            for (int c = 0; c < 8; ++c)
                for (int i = 0; i < 3; ++i) bones[b].BoundingBox[c][i] = c >> i & 1 ? high[i] : low[i];
        }
        BMD& model = models[trial % 4];
        std::memset(&model, 0, sizeof(model));
        model.NumBones = (short)boneCount; model.NumActions = (short)actionCount;
        model.Bones = reinterpret_cast<decltype(model.Bones)>(bones);
        model.Actions = reinterpret_cast<decltype(model.Actions)>(actions);
        map = trial;   // otro mapa: se vuelve a medir
        const float radius = ModelBounds_Radius(trial % 4);
        float farthest = 0.0f;
        for (int a = 0; a < actionCount; ++a)
            for (int f = 0; f < actions[a].FrameCount; ++f) {
                float pose[6][12];
                for (int b = 0; b < boneCount; ++b) {
                    float local[12] = {};
                    QuatToMatrix(turns[b][a][f], local, 0, 0);
                    // La raíz de una acción trabada se queda en el primer cuadro a lo largo y a lo ancho.
                    const int from = b == 0 && actions[a].LockPositions ? 0 : f;
                    local[3] = places[b][a][from][0]; local[7] = places[b][a][from][1]; local[11] = places[b][a][f][2];
                    if (bones[b].Parent < 0) memcpy(pose[b], local, sizeof(local));
                    else R_ConcatTransforms(pose[bones[b].Parent], local, pose[b]);
                }
                for (Vertex& v : vertices) {
                    float at[3];
                    Vector_Transform(v.at, pose[v.bone], at);
                    farthest = (std::max)(farthest, Length(at));
                }
            }
        Require(radius >= farthest, "un vértice queda afuera del radio");
        Require(radius <= farthest * 1.05f + 60.0f * 1.8f, "el radio es demasiado grande");
    }
    Require(ModelBounds_Radius(-1) == 0.0f && ModelBounds_Radius(4) == 0.0f, "modelo que no existe");
}

// Los modelos de la escena: una bola del radio que se quiera.
float s_radius;
void Pose()
{
    gWindow.aspect = Random(1.2f, 2.4f);
    FirstPerson::weight = (float)(Random(0.0f, 1.0f) < 0.3f);
    CameraFOV = FirstPerson::weight > 0.0f ? 60.0f : 50.0f;
    CameraViewFar = Random(3000.0f, 14000.0f);
    for (int i = 0; i < 2; ++i) CameraPosition[i] = Random(3000.0f, 22600.0f);
    CameraPosition[2] = Random(150.0f, 1600.0f);
    float turn[3] = { Random(-95.0f, -20.0f), 0.0f, Random(-180.0f, 180.0f) };
    // Matrix_BuildFromEuler lleva de la cámara al mundo; la vista es la vuelta.
    float right[3], up[3], back[3];
    const float pitch = turn[0] * 0.017453292f, yaw = turn[2] * 0.017453292f;
    // glRotatef(pitch, x) · glRotatef(yaw, z)
    right[0] = std::cos(yaw); right[1] = -std::sin(yaw); right[2] = 0.0f;
    up[0] = std::cos(pitch) * std::sin(yaw); up[1] = std::cos(pitch) * std::cos(yaw); up[2] = -std::sin(pitch);
    back[0] = std::sin(pitch) * std::sin(yaw); back[1] = std::sin(pitch) * std::cos(yaw); back[2] = std::cos(pitch);
    for (int i = 0; i < 3; ++i) { view[i] = right[i]; view[4 + i] = up[i]; view[8 + i] = back[i]; }
    view[3] = view[7] = view[11] = 0.0f;
    Camera_SetupFrustum(1.0f, CameraPosition);
}
// Un punto de la pantalla a una distancia cualquiera, hasta donde se cierra la niebla.
void Seen(float* out)
{
    const float half = std::tan(CameraFOV * 0.5f * 0.017453292f), deep = Random(20.0f, CameraViewFar * 0.85f);
    float at[3] = { Random(-1.0f, 1.0f) * half * gWindow.aspect * deep, Random(-1.0f, 1.0f) * half * deep, -deep };
    Vector_InverseRotate(at, view, out);
    for (int i = 0; i < 3; ++i) out[i] += CameraPosition[i];
}

int main()
{
    Bounds();
    int cut = 0, kept = 0;
    for (int trial = 0; trial < 4000; ++trial) {
        Pose();
        Gfx::shadows = trial % 2;
        for (int i = 0; i < 40; ++i) {
            float point[3], away[3];
            Seen(point);
            OBJECT object{};
            object.Type = 7; object.Scale = Random(0.3f, 2.0f);
            s_radius = Random(10.0f, 1200.0f) / object.Scale;
            const float radius = s_radius * object.Scale, reach = Random(0.0f, radius);
            Direction(away);
            for (int k = 0; k < 3; ++k) object.Position[k] = point[k] + away[k] * reach;
            Require(LookAt(object, Gfx::shadows).onScreen, "se ve y no se dibuja");
            if (Gfx::shadows) {
                // `point` es suelo que se ve; la sombra le llega de algo a `up` de alto, de un
                // objeto parado a esa misma altura.
                const float side = Random(-3.14f, 3.14f), tall = Random(0.0f, radius);
                float top[3] = { point[0] + std::cos(side) * tall * 0.5f, point[1] + std::sin(side) * tall * 0.5f, point[2] + tall };
                const float wide = std::sqrt(radius * radius - tall * tall) * Random(0.0f, 1.0f), where = Random(-3.14f, 3.14f);
                object.Position[0] = top[0] + std::cos(where) * wide;
                object.Position[1] = top[1] + std::sin(where) * wide;
                object.Position[2] = point[2];
                Require(LookAt(object, true).onScreen, "se ve su sombra y no se dibuja");
            }
            // Y lo que está bien a la espalda no va (las caras salen de los ojos a 29 grados o más).
            for (int k = 0; k < 3; ++k) object.Position[k] = CameraPosition[k] + view[8 + k] * (radius * 1.25f + 150.0f) * 2.1f;
            Require(!LookAt(object, Gfx::shadows).onScreen, "dibuja lo que está atrás");
            // Al azar alrededor: el recorte sirve para algo.
            for (int k = 0; k < 2; ++k) object.Position[k] = CameraPosition[k] + Random(-CameraViewFar, CameraViewFar);
            object.Position[2] = 0.0f;
            ++(LookAt(object, Gfx::shadows).onScreen ? kept : cut);
        }
    }
    Require(cut > kept, "no recorta casi nada");

    // Lo que de lejos no se nota: nunca algo grande o cercano, y siempre lo que tapa la niebla.
    for (int trial = 0; trial < 4000; ++trial) {
        Pose();
        OBJECT object{};
        object.Type = 7; object.Scale = 1.0f;
        s_radius = Random(10.0f, 1500.0f);
        float away[3];
        Direction(away);
        const float distance = Random(0.0f, CameraViewFar);
        for (int k = 0; k < 3; ++k) object.Position[k] = CameraPosition[k] + away[k] * distance;
        const bool noticed = LookAt(object, false).noticed;
        // Lo que ocupa en una pantalla de 1080 de alto, y lo que la niebla deja de él.
        const float pixels = s_radius * 2.0f / distance / std::tan(CameraFOV * 0.5f * 0.017453292f) * 540.0f, left = Camera_Seen(distance);
        if (distance <= s_radius) Require(noticed, "saca lo que rodea a la cámara");
        if (!noticed) Require(pixels * left < 4.0f, "saca algo que todavía se nota");
        if (distance < Camera_FogStart() && pixels > 5.0f) Require(noticed, "saca algo que se ve sin niebla");
        if (left < 0.001f && distance > s_radius) Require(!noticed, "deja lo que tapa la niebla");
    }
    s_radius = 0.0f;
    OBJECT unknown{};
    const Look look = LookAt(unknown, true);
    Require(look.noticed && look.onScreen && look.shades, "un modelo sin medir se dibuja siempre");

    // El suelo: lomas y barrancos; el bloque de cualquier punto que se ve se arma.
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x)
            BackTerrainHeight[y * 256 + x] = 180.0f + 160.0f * std::sin(x * 0.31f) * std::cos(y * 0.27f) + ((x / 9 + y / 7) % 5 == 0 ? 120.0f : 0.0f) + Random(-12.0f, 12.0f);
    int blocks = 0, missing = 0;
    for (int trial = 0; trial < 4000; ++trial) {
        Pose();
        Gfx::shadows = trial % 2;
        for (int i = 0; i < 40; ++i) {
            // Un rayo desde los ojos hasta donde toca el suelo.
            float point[3], at[3];
            Seen(point);
            bool hit = false;
            for (float t = 0.0f; t < 1.0f && !hit; t += 0.004f) {
                for (int k = 0; k < 3; ++k) at[k] = CameraPosition[k] + (point[k] - CameraPosition[k]) * t;
                if (at[0] < 0.0f || at[1] < 0.0f || at[0] >= 25100.0f || at[1] >= 25100.0f) break;
                const int x = (int)(at[0] * 0.01f), y = (int)(at[1] * 0.01f);
                const float fx = at[0] * 0.01f - x, fy = at[1] * 0.01f - y;
                const float* h = BackTerrainHeight + y * 256 + x;
                hit = at[2] <= (h[0] * (1 - fx) + h[1] * fx) * (1 - fy) + (h[256] * (1 - fx) + h[257] * fx) * fy;
            }
            if (!hit) continue;
            ++blocks;
            Require(BlockOnScreen((int)(at[0] * 0.01f) & ~3, (int)(at[1] * 0.01f) & ~3), "falta el suelo que se ve");
        }
        for (int i = 0; i < 40; ++i) missing += !BlockOnScreen((int)Random(0.0f, 62.9f) * 4, (int)Random(0.0f, 62.9f) * 4);
    }
    Require(blocks > 20000 && missing > 80000, "el suelo no se probó");
    std::printf("ScreenCulling: 300 modelos medidos, 160000 objetos y %d puntos del suelo a la vista; de los que están alrededor se recorta el %d%%\n", blocks, cut * 100 / (cut + kept));
}
'''


def harness():
    camera = read_source("src/render/Camera.cpp")
    math = read_source("src/game/math/Math_3D.cpp")
    legacy = read_source("src/render/Render_LegacyTransforms.cpp")
    objects = read_source("src/render/Terrain_Render.cpp")
    look = objects[objects.index("struct Look {"):]
    look = look[:look.index("\n}\n}") + 2]
    bounds = read_source("src/render/ModelBounds.cpp")
    bounds = re.sub(r'^#include "(?!assets/model/ModelTypes\.h).*\n', "", bounds, flags=re.M)
    bounds = bounds.replace('"assets/model/ModelTypes.h"', '"' + (ROOT / "src/assets/model/ModelTypes.h").as_posix() + '"')
    frustum = function(camera, "Camera_SetupFrustum") + function(camera, "Frustum_TestSphere")
    # Los planos y las esquinas son globales sueltos: los que no son float van por Ff().
    names = sorted(set(re.findall(r"\b(?:DAT_[0-9a-f]+|Frustrum[A-Z]\w*)\b", frustum)))
    globals_source = read_source("src/globals.cpp")
    declared = ""
    for name in names:
        found = re.search(r"^(float|DWORD|int|uint|unsigned int|undefined4)\s+" + name + r"\s*[=;]", globals_source, re.M)
        declared += (found.group(1) if found and found.group(1) != "undefined4" else "DWORD") + " " + name + ";\n"
    transforms = "".join(function(legacy, n) for n in ("R_ConcatTransforms", "QuatToMatrix"))
    math_bodies = "".join(function(math, n) for n in ("Vector_InverseRotate", "Triangle_ComputeNormal", "Vector_Transform"))
    fog = "".join(function(camera, n) for n in ("Camera_FogEnd", "Camera_FogStart", "Camera_Seen"))
    # LookAt mide con ModelBounds_Radius; en la escena, una bola del radio que se quiera.
    scene = look.replace("ModelBounds_Radius(object.Type)", "s_radius")
    parts = MAIN.split("void Pose()\n", 1)
    pack = "\n#pragma pack(push,1)\n%s\n#pragma pack(pop)\n"
    return (SERVICES + pack % record(read_source("src/game/entity/EntityTypes.h"), "OBJECT") + declared + '#include "' + (ROOT / "src/render/DrawDistance.h").as_posix() + '"\n'
            + math_bodies + transforms + frustum + fog
            + bounds.split("// La cuenta de BMD_Animation", 1)[0] + MODELS
            + "// La cuenta de BMD_Animation" + bounds.split("// La cuenta de BMD_Animation", 1)[1]
            + parts[0] + scene + "\n" + function(read_source("src/render/Terrain_RenderBlocks.cpp"), "BlockOnScreen")
            + "void Pose()\n" + parts[1])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="mu-screen-culling-") as temp:
        print(build_and_run(Path(temp) / "current", harness(), args), end="")


if __name__ == "__main__":
    main()
