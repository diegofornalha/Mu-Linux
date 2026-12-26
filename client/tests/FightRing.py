#!/usr/bin/env python3
"""El ring de Lorencia: quién puede pegarle a quién, los caminos de la plaza y su zona.

Compila FightRing.cpp entero con el lector de maps.toml, el buscador de caminos de los
clicks (Path_FindRoute) y el del doble click en el mapa (CAutoWalk::BuildPath), sobre el
Terrain1.att de verdad:

- arriba del ring se le pega a cualquier jugador vivo que no sea de la party ni uno mismo;
  desde afuera, hacia afuera, en otro mapa o en una guerra de guilds no hay rivales;
- quien cruza la plaza rodea el ring, y quien sube o baja pasa por una de las escaleras;
- las piezas toman la luz del centro y el borde no se oscurece por la inclinación.

Además compara la zona en los lugares donde está escrita: maps.toml, los dos .att del
cliente, y Terrain1.att, Zones.toml y el portal de llegada del server.
"""
import argparse
from pathlib import Path
import re
import tempfile
import tomllib

from SceneObjectPointer import ROOT, build_and_run, function

SERVER = ROOT.parent / "server/MuServer/Data"
MAP = ROOT / "bin/Client/Content/map"
TERRAIN = MAP / "00-Lorencia/terrain"
STAIR = 6          # las escaleras están a mitad de los lados este y oeste
ARRIVAL_GATE = 17

FIXTURE = r'''
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <queue>
#include <string>
#include <vector>
#define __cdecl
using DWORD = std::uint32_t; using BYTE = std::uint8_t;
// El lector de maps.toml avisa acá de una línea rechazada; el buscador, de un camino que no hay (vacío).
static void DbgLogPublic(const char* msg) { if (*msg) { std::printf("%s\n", msg); std::exit(1); } }

struct OBJECT { BYTE Kind; bool Live; float Position[3]; };
struct Fields { OBJECT Object; int PositionX, PositionY; BYTE Dead; char Name[24]; };
struct CHARACTER : Fields { BYTE rest[CHARACTER_STRIDE - sizeof(Fields)]; };
static_assert(sizeof(CHARACTER) == CHARACTER_STRIDE);
CHARACTER pool[400];
std::uintptr_t CharactersClient = reinterpret_cast<std::uintptr_t>(pool);
char* Hero = reinterpret_cast<char*>(pool);
CHARACTER* AsCharacter(std::uintptr_t p) { return reinterpret_cast<CHARACTER*>(p); }
CHARACTER* AsCharacter(void* p) { return static_cast<CHARACTER*>(p); }
namespace EntityName { const char* Get(const CHARACTER* c) { return c->Name; } }
int PartyNumber; char party[5][24];
const char* Party_GetName(int i) { return party[i]; }
int EnableGuildWar, currentMap, SceneFlag = 5;
BYTE TerrainWall[256 * 256];
float TerrainLight[256 * 256 * 3], BackTerrainLight[256 * 256 * 3];
struct PathContext { int Length; BYTE PathX[500], PathY[500]; };
PathContext* DAT_05826df4;
int PATH_FindPath(PathContext*, int, float, int, int, int, int, float) { return 0; }
int Terrain_GetTileIndex(unsigned x, unsigned y) { return (int)(y * 256 + x); }
namespace Platform {
struct Clock { DWORD Ticks() const { return 0; } };
Clock& GetTimer() { static Clock clock; return clock; }
template <class... A> void TextFormat(char* out, A&&...) { *out = 0; }
}

void Require(bool ok, const char* what) { if (!ok) { std::printf("FALLA: %s\n", what); std::exit(1); } }
unsigned seed = 7;
int Random(int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) & 0x7FFF) % n; }
'''

MANAGER = r'''
struct { const MapInfo& Current() const { return MapInfo_Get(currentMap); } int GetCurrentMap() const { return currentMap; } } gMapManager;
'''

MAIN = r'''
FightRing::Area ring;
bool Inside(int x, int y) { return x >= ring.x0 && x <= ring.x1 && y >= ring.y0 && y <= ring.y1; }
bool Open(int x, int y) { return TerrainWall[y * 256 + x] < 2; }
bool Stair(int x, int y) { return (x == ring.x0 - 1 || x == ring.x1 + 1) && (y == STAIR_Y - 1 || y == STAIR_Y); }

void Reset()
{
    std::memset(pool, 0, sizeof(pool));
    for (int i = 0; i < 400; ++i) {
        CHARACTER& c = pool[i];
        c.Object.Kind = 1; c.Object.Live = true;
        c.PositionX = ring.x0 + i % 10; c.PositionY = ring.y0 + i / 40;
        std::snprintf(c.Name, sizeof(c.Name), "Jugador%03d", i);
    }
    PartyNumber = 0; EnableGuildWar = 0; currentMap = 0;
}

int Rules()
{
    int hits = 0;
    Reset();
    for (int hy = ring.y0 - 3; hy <= ring.y1 + 3; ++hy)
        for (int hx = ring.x0 - 3; hx <= ring.x1 + 3; ++hx)
            for (int ry = ring.y0 - 3; ry <= ring.y1 + 3; ++ry)
                for (int rx = ring.x0 - 3; rx <= ring.x1 + 3; ++rx) {
                    pool[0].PositionX = hx; pool[0].PositionY = hy;
                    pool[7].PositionX = rx; pool[7].PositionY = ry;
                    const bool hit = FightRing::CanHit(7);
                    Require(hit == (Inside(hx, hy) && Inside(rx, ry)), "sólo se pega con los dos arriba");
                    hits += hit;
                }
    Reset(); Require(FightRing::CanHit(7) && FightRing::CanHit(399), "un rival arriba");
    Require(!FightRing::CanHit(0), "a uno mismo");
    Require(!FightRing::CanHit(-1) && !FightRing::CanHit(400), "sin objetivo");
    Reset(); pool[7].Object.Kind = 2; Require(!FightRing::CanHit(7), "un monstruo va por su regla");
    Reset(); pool[7].Object.Kind = 4; Require(!FightRing::CanHit(7), "un NPC");
    Reset(); pool[7].Object.Live = false; Require(!FightRing::CanHit(7), "un lugar vacío");
    Reset(); pool[7].Dead = 1; Require(!FightRing::CanHit(7), "un muerto");
    Reset(); EnableGuildWar = 1; Require(!FightRing::CanHit(7), "en guerra de guilds");
    Reset(); currentMap = 2; Require(!FightRing::CanHit(7), "en otro mapa");
    Reset(); PartyNumber = 2; std::strcpy(party[0], pool[0].Name); std::strcpy(party[1], pool[7].Name);
    Require(!FightRing::CanHit(7) && FightRing::CanHit(8), "el de la party no, los demás sí");
    PartyNumber = 0; Require(FightRing::CanHit(7), "la party que ya no existe no protege");
    Reset(); Hero = nullptr; Require(!FightRing::CanHit(7), "sin héroe"); Hero = reinterpret_cast<char*>(pool);
    return hits;
}

// Un paso: libre, de a una casilla, sin meterse al ring salvo que se venga o se vaya de él, y
// por la escalera.
void Step(int px, int py, int x, int y, bool through)
{
    Require(std::abs(x - px) <= 1 && std::abs(y - py) <= 1, "un paso salta");
    Require(Open(x, y), "un paso pisa una pared");
    Require(through || !Inside(x, y), "cruza la plaza por arriba del ring");
    if (Inside(px, py) != Inside(x, y))
        Require(Stair(px, py) || Stair(x, y), "sube o baja por fuera de la escalera");
}

// Como los clicks: tramos de hasta 15 casillas hasta llegar.
bool Click(int x, int y, int tx, int ty)
{
    const bool through = Inside(x, y) || Inside(tx, ty);
    for (int leg = 0; leg < 12; ++leg) {
        if (x == tx && y == ty) return true;
        BYTE path[0x40] = {};
        if (!Path_FindRoute(x, y, tx, ty, path, 0.0f)) return false;
        const int n = path[2];
        Require(n >= 2 && n <= 15 && path[3] == x && path[0x12] == y, "la ruta no arranca donde se está");
        for (int i = 1; i < n; ++i) Step(path[2 + i], path[0x11 + i], path[3 + i], path[0x12 + i], through);
        x = path[2 + n]; y = path[0x11 + n];
    }
    return false;
}

int longest;
void Map(int x, int y, int tx, int ty)
{
    pool[0].Object.Position[0] = x * 100.0f + 50.0f; pool[0].Object.Position[1] = y * 100.0f + 50.0f;
    const bool through = Inside(x, y) || Inside(tx, ty);
    Require(gAutoWalk.Start(tx, ty), "el doble click en el mapa no encuentra camino");
    int px = x, py = y;
    for (int i = 0; i < gAutoWalk.m_Count; ++i) {
        Step(px, py, gAutoWalk.m_PathX[i], gAutoWalk.m_PathY[i], through);
        px = gAutoWalk.m_PathX[i]; py = gAutoWalk.m_PathY[i];
    }
    Require(px == tx && py == ty, "el doble click en el mapa no llega");
    longest = std::max(longest, gAutoWalk.m_Count);
}

int main()
{
    std::FILE* file = std::fopen("Terrain1.att", "rb");
    Require(file != nullptr, "falta Terrain1.att");
    std::fseek(file, 3, SEEK_SET);
    Require(std::fread(TerrainWall, 1, sizeof(TerrainWall), file) == sizeof(TerrainWall), "Terrain1.att corto");
    std::fclose(file);

    ring = FightRing::Current();
    Require(ring.Exists(), "Lorencia no tiene ring");
    for (int m = 1; m < 41; ++m) { currentMap = m; Require(!FightRing::Current().Exists(), "otro mapa con ring"); }
    currentMap = 0;
    const int hits = Rules();
    Reset();

    // La plaza, contando lo que se ve en una pantalla.
    const int x0 = ring.x0 - 14, x1 = ring.x1 + 14, y0 = ring.y0 - 14, y1 = ring.y1 + 14;
    std::vector<std::pair<int, int>> out, in;
    {   // Sólo casillas a las que se llega caminando (hay patios cerrados).
        static bool seen[65536]; std::queue<int> todo;
        todo.push((ring.y0 - 3) * 256 + ring.x1 + 4); seen[todo.front()] = true;
        while (!todo.empty()) {
            const int at = todo.front(), x = at & 255, y = at >> 8; todo.pop();
            if (x >= x0 && x <= x1 && y >= y0 && y <= y1) (Inside(x, y) ? in : out).push_back({ x, y });
            for (int d = 0; d < 4; ++d) {
                const int n = at + (d == 0 ? 1 : d == 1 ? -1 : d == 2 ? 256 : -256);
                if (n < 0 || n > 65535 || seen[n] || !Open(n & 255, n >> 8)) continue;
                seen[n] = true; todo.push(n);
            }
        }
    }
    Require((int)in.size() == (ring.x1 - ring.x0 + 1) * (ring.y1 - ring.y0 + 1), "no se llega a todo el ring");
    int arrived = 0, tried = 0;
    for (int trial = 0; trial < 4000; ++trial) {
        const auto& from = trial % 4 == 1 ? in : out;
        const auto& to = trial % 4 == 2 ? in : out;
        const auto a = from[Random((int)from.size())], b = to[Random((int)to.size())];
        if (a == b) continue;
        ++tried; arrived += Click(a.first, a.second, b.first, b.second);
        if (trial % 4 != 3) Map(a.first, a.second, b.first, b.second);
    }
    // El buscador de los clicks mira 500 casillas: detrás de una casa se queda corto, con ring o sin él.
    Require(arrived * 100 >= tried * 97, "los clicks no llegan");
    for (const auto& a : in) for (const auto& b : in) if (a != b && Random(9) == 0) Require(Click(a.first, a.second, b.first, b.second), "no se camina arriba");

    // Luz: 0.1 .. 0.9 en el terreno y otra con la inclinación.
    for (int i = 0; i < 65536 * 3; ++i) { TerrainLight[i] = (float)(i % 9 + 1) * 0.1f; BackTerrainLight[i] = TerrainLight[i] * 0.5f; }
    FightRing::FlattenLight();
    for (int y = 0; y < 256; ++y) for (int x = 0; x < 256; ++x) {
        const bool flat = x >= ring.x0 - 1 && x <= ring.x1 + 2 && y >= ring.y0 - 1 && y <= ring.y1 + 2;
        const int i = (y * 256 + x) * 3;
        Require(BackTerrainLight[i] == TerrainLight[i] * (flat ? 1.0f : 0.5f), "la inclinación se saca sólo en el ring");
    }
    const int centre = ((ring.y0 + ring.y1 + 1) / 2 * 256 + (ring.x0 + ring.x1 + 1) / 2) * 3;
    for (int type = 0; type < 160; ++type) {
        float rgb[3] = { -1, -1, -1 };
        const bool piece = type >= FightRing::FirstPiece && type <= FightRing::LastPiece;
        Require(FightRing::PieceLight(type, rgb) == piece, "las piezas son las del ring");
        Require(piece ? !std::memcmp(rgb, BackTerrainLight + centre, 12) : rgb[0] == -1, "la luz del centro");
    }
    currentMap = 3; float rgb[3]; Require(!FightRing::PieceLight(FightRing::FirstPiece, rgb), "en otro mapa es otro objeto");
    std::printf("%d %d %d %d\n", ring.x0, ring.y0, ring.x1, ring.y1);
    std::printf("Ring: %d posiciones de pelea; %d de %d clicks llegan y ninguno lo atraviesa; ruta más larga del mapa %d\n", hits, arrived, tried, longest);
}
'''


def source(path):
    text = (ROOT / path).read_text(encoding="utf-8").replace("#pragma once", "")
    return re.sub(r'^#include "[^\n]*\n', "", text, flags=re.M)


def harness():
    path = source("src/game/path/Path_Legacy.cpp")
    walk = source("src/game/core/AutoWalk.cpp")
    return "\n".join([
        FIXTURE, source("src/game/core/MapInfoTable.h"), source("src/assets/data/TomlLines.h"),
        source("src/game/core/MapInfoTable.cpp").replace('extern "C" void DbgLogPublic(const char* msg);', ""),
        MANAGER, source("src/game/core/FightRing.h"), source("src/game/core/FightRing.cpp"),
        function(path, "PF_AStar"), function(path, "Path_FindRoute"),
        source("src/game/core/AutoWalk.h").replace("private:", "public:"),
        walk[walk.index("CAutoWalk gAutoWalk;"):walk.index("void CAutoWalk::Tick()")],
        MAIN.replace("STAIR_Y", f"(ring.y0 + {STAIR - 1})")])


def decrypted(path):
    # MapFileDecrypt y después BuxConvert, como OpenTerrainAttribute.
    key = (0xD1, 0x73, 0x52, 0xF6, 0xD2, 0x9A, 0xCB, 0x27, 0x3E, 0xAF, 0x59, 0x31, 0x37, 0xB3, 0xE7, 0xA2)
    rolling, out = 0x5E, bytearray()
    for i, value in enumerate(path.read_bytes()):
        out.append((((value ^ key[i % 16]) - rolling) & 0xFF) ^ (0xFC, 0xCF, 0xAB)[i % 3])
        rolling = (value + 0x3D) & 0xFF
    return bytes(out)


def zones(area):
    x0, y0, x1, y1 = area
    inside = {(x, y) for x in range(x0, x1 + 1) for y in range(y0, y1 + 1)}
    border = {(x, y) for x in range(x0 - 1, x1 + 2) for y in range(y0 - 1, y1 + 2)} - inside
    stairs = {(x, y) for x in (x0 - 1, x1 + 1) for y in (y0 + STAIR - 2, y0 + STAIR - 1)}
    client = (TERRAIN / "Terrain1.att").read_bytes()
    if client != (SERVER / "Terrain/Terrain1.att").read_bytes():
        raise RuntimeError("Terrain1.att del cliente y del server difieren")
    wide = decrypted(TERRAIN / "EncTerrain1.att")
    grids = {"Terrain1.att": client[3:], "EncTerrain1.att": wide[4::2]}
    for name, grid in grids.items():
        if len(grid) != 65536:
            raise RuntimeError(f"{name}: tamaño")
        at = lambda c: grid[c[1] * 256 + c[0]]
        if any(at(c) != 0 for c in inside):
            raise RuntimeError(f"{name}: zona segura o pared adentro del ring")
        if any(not at(c) & 1 for c in border):
            raise RuntimeError(f"{name}: el borde no es zona segura")
        if any(at(c) != 1 for c in stairs) or any(not at(c) & 4 for c in border - stairs):
            raise RuntimeError(f"{name}: al ring se sube sólo por las escaleras")
    load = lambda name: tomllib.loads((SERVER / "Maps/00-Lorencia" / name).read_text(encoding="utf-8"))
    if load("Zones.toml")["pk_free"] != [area]:
        raise RuntimeError("pk_free de Zones.toml no es el ring")
    gx0, gy0, gx1, gy1 = next(g["area"] for g in load("Gates.toml")["gate"] if g["index"] == ARRIVAL_GATE)
    arrival = {(x, y) for x in range(gx0, gx1) for y in range(gy0, gy1)}   # CGate::GetGate no sortea el final
    if arrival & (inside | border) or any(client[3 + y * 256 + x] != 1 for x, y in arrival):
        raise RuntimeError("se llega a Lorencia arriba del ring o en un lugar que no es seguro")
    return len(inside), len(arrival)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    args = parser.parse_args()
    files = {"Content/map/maps.toml": (MAP / "maps.toml").read_bytes(),
             "Terrain1.att": (TERRAIN / "Terrain1.att").read_bytes()}
    with tempfile.TemporaryDirectory(prefix="mu-fight-ring-") as temp:
        lines = build_and_run(Path(temp) / "current", harness(), args, files).splitlines()
    inside, arrival = zones([int(v) for v in lines[-2].split()])
    print(f"{lines[-1]}; {inside} casillas de pelea iguales en el cliente y el server, {arrival} de llegada")


if __name__ == "__main__":
    main()
