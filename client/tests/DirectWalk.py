#!/usr/bin/env python3
"""Caminar sosteniendo una dirección, con el andador del cliente y la regla del server.

Compila DirectWalk.cpp entero junto al MovePath de producción y a una copia de lo
que hace el GameServer con el 0x10 (CGMoveRecv, MoveCheckPath, ObjectMoveProc y el
presupuesto de movimiento). Un jugador aprieta y suelta direcciones al azar, con
cuadros y red irregulares: el server no puede rechazar un tramo, el héroe no puede
pisar una pared, tiene que parar enseguida al soltar y los dos tienen que terminar
en la misma casilla. No prueba la animación ni el resto de Player_ProcessInput.
"""
import argparse
from pathlib import Path
import re
import tempfile

from SceneObjectPointer import ROOT, build_and_run, function, read_source

FIXTURE = r'''
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iterator>
#include <math.h>
#include <vector>
#define __cdecl
using DWORD = std::uint32_t; using BYTE = std::uint8_t; using byte = unsigned char;

struct OBJECT { float Position[3], Angle[3], Alpha; BYTE CurrentAction, Teleport; };
struct CHARACTER {
    BYTE prefix[0x200];
    int PositionX, PositionY;
    BYTE Movement, MovementType, TargetX, TargetY, JumpTime;
    int SkillStage;
    BYTE PathCurrent, PathSubstep, PathNum, PathX[15], PathY[15];
    OBJECT Object;
};
CHARACTER* AsCharacter(void* p) { return static_cast<CHARACTER*>(p); }
OBJECT* AsObject(void* p) { return &AsCharacter(p)->Object; }

CHARACTER* Hero;
BYTE TerrainWall[256 * 256];
float CameraAngle[3] = { 0.0f, 0.0f, -45.0f };
DWORD MouseUpdateTime, MouseUpdateTimeMax, TargetX, TargetY;
int EditFlag, Attacking = -1, SelectedCharacter = -1, currentMap;
bool skillActive;
struct { int GetCurrentMap() const { return currentMap; } } gMapManager;
namespace SkillToggle { bool IsActive() { return skillActive; } }
namespace FirstPerson { float ControlYaw() { return CameraAngle[2]; } }
double realTime;
namespace Platform { struct Clock { DWORD Ticks() const { return (DWORD)realTime; } }; Clock& GetTimer() { static Clock clock; return clock; } }

void Fail(const char* what);
void Require(bool ok, const char* what) { if (!ok) Fail(what); }

// El 0x10 que vuelve: le avisa al cliente dónde termina el camino aceptado.
struct Echo { double at; int x, y; };
std::deque<Echo> back;
double latency, jitter;   // de ida y de vuelta
unsigned seed;
int Random(int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) & 0x7FFF) % n; }
double Delay() { return latency + (jitter > 0 ? Random(1000) * 0.001 * jitter : 0.0); }
// TCP: llegan en orden.
void Answer(int x, int y) { back.push_back({ std::max(realTime + Delay(), back.empty() ? 0.0 : back.back().at), x, y }); }

// ── Server ──────────────────────────────────────────────────────────────────
// CGMoveRecv: descarta en silencio lo que llega a menos de 100 ms, no acepta un
// inicio a más de 4 casillas ni un salto sin presupuesto, y ningún paso sobre una
// pared (4) o sin suelo (8).
struct Packet { double at; int x, y, dir, count; int steps[15]; };
struct Server {
    int x, y, count = 0, current = 0, pathX[16], pathY[16], dirs[16];
    double pathTime = 0, lastMove = -1000, budget = 2000, budgetTime = 0;
    int received = 0, dropped = 0, farthest = 0;
    double lowest = 2000;
    bool Charge(double cost) {
        budget = std::min(budget + (realTime - budgetTime), 2000.0) - cost;
        budgetTime = realTime;
        lowest = std::min(lowest, budget);
        if (budget < 0) { budget = 0; return false; }
        return true;
    }
    static bool Closed(int tx, int ty) { return (TerrainWall[ty * 256 + tx] & (4 | 8)) != 0; }
    void Receive(const Packet& p) {
        static const int road[8][2] = { { -1, -1 }, { 0, -1 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 } };
        ++received;
        if (realTime - lastMove < 100) { ++dropped; return; }
        lastMove = realTime;
        const int d = std::max(std::abs(p.x - x), std::abs(p.y - y));
        farthest = std::max(farthest, d);
        Require(d <= 4, "el server rechaza: inicio lejos");
        Require(d == 0 || Charge(d * 250), "el server rechaza: salto sin presupuesto");
        count = p.count > 1 ? p.count : 0;
        current = count ? 1 : 0;
        pathX[0] = p.x; pathY[0] = p.y; dirs[0] = p.dir;
        for (int i = 1; i < p.count; ++i) {
            pathX[i] = pathX[i - 1] + road[p.steps[i]][0];
            pathY[i] = pathY[i - 1] + road[p.steps[i]][1];
            dirs[i] = p.steps[i];
            Require(!Closed(pathX[i], pathY[i]), "el server rechaza: un paso pisa una pared");
        }
        x = p.x; y = p.y;
        Answer(pathX[p.count - 1], pathY[p.count - 1]);
    }
    // Cada 100 ms: 400 ms por casilla y 520 en diagonal.
    void Move() {
        if (count == 0 || realTime - pathTime <= (dirs[current] % 2 == 0 ? 520 : 400)) return;
        x = pathX[current]; y = pathY[current];
        pathTime = realTime;
        Charge(250);
        if (++current >= count) current = count = 0;
    }
} server;

// ── Red ─────────────────────────────────────────────────────────────────────
std::deque<Packet> wire;
std::vector<double> turns;
int sent;
bool clicking, lastIsClick;   // de quién es el último camino mandado
double lastClick;
int Direction(int dx, int dy) {
    Require(std::abs(dx) <= 1 && std::abs(dy) <= 1, "un paso salta casillas");
    if (dy < 0) return dx < 0 ? 0 : dx == 0 ? 1 : 2;
    if (dy == 0) return dx > 0 ? 3 : dx < 0 ? 7 : 0;
    return dx > 0 ? 4 : dx == 0 ? 5 : 6;
}
// Lo que hace Combat_SendMovePathPacket con el camino del personaje.
void Combat_SendMovePathPacket(CHARACTER* c, OBJECT*) {
    MouseUpdateTimeMax = c->PathNum < 3 ? 0 : c->PathNum == 3 ? 5 : c->PathNum * 3 + 4;
    Packet p{};
    p.x = c->PathX[0]; p.y = c->PathY[0]; p.count = c->PathNum;
    p.dir = Direction(c->PathX[0] - c->TargetX, c->PathY[0] - c->TargetY);
    for (int i = 1; i < p.count; ++i) {
        Require(c->PathX[i] != c->PathX[i - 1] || c->PathY[i] != c->PathY[i - 1], "un paso en el lugar");
        p.steps[i] = Direction(c->PathX[i] - c->PathX[i - 1], c->PathY[i] - c->PathY[i - 1]);
    }
    p.at = std::max(realTime + Delay(), wire.empty() ? 0.0 : wire.back().at);
    wire.push_back(p);
    c->Movement = 1;
    lastIsClick = clicking;
    ++sent;
}
struct { void SendC1(const BYTE* packet, int size) { Require(size == 5 && packet[2] == 0x18, "0x18"); turns.push_back(realTime); } } gNetwork;
'''

MAIN = r'''
CHARACTER heroMemory;
CHARACTER* hero = &heroMemory;
float speed;
const char* scene = "";
void Fail(const char* what) {
    std::printf("FALLA (%s, t=%.0f, héroe %.0f,%.0f casilla %d,%d, server %d,%d): %s\n", scene, realTime,
        hero->Object.Position[0], hero->Object.Position[1], hero->PositionX, hero->PositionY, server.x, server.y, what);
    std::exit(1);
}

int TileX() { return (int)(hero->Object.Position[0] * 0.01f); }
int TileY() { return (int)(hero->Object.Position[1] * 0.01f); }

// El andador de Player_ProcessInput.
void Walker() {
    if (hero->Movement == 0) return;
    if (!MovePath_IDA_0043EA20(reinterpret_cast<char*>(hero), 1)) {
        const float a = hero->Object.Angle[2] * 0.017453292f;
        hero->Object.Position[0] += std::sin(a) * speed;
        hero->Object.Position[1] -= std::cos(a) * speed;
        return;
    }
    hero->PathCurrent = hero->PathSubstep = hero->PathNum = 0;
    hero->JumpTime = 0;
    hero->Movement = 0;
}

void Start(int x, int y, unsigned newSeed) {
    Hero = hero;
    std::memset(hero, 0, sizeof(*hero));
    hero->PositionX = hero->TargetX = x; hero->PositionY = hero->TargetY = y;
    hero->Object.Position[0] = (x + 0.5f) * 100.0f; hero->Object.Position[1] = (y + 0.5f) * 100.0f;
    hero->Object.Alpha = 1.0f; hero->Object.CurrentAction = 1;
    server = Server{}; server.x = x; server.y = y; server.budgetTime = realTime;
    wire.clear(); back.clear(); turns.clear(); sent = 0; seed = newSeed;
    MouseUpdateTime = MouseUpdateTimeMax = 0;
    ++currentMap;   // empieza de cero
}

double frameAcc, serverAcc;
int minFrame, maxFrame;
float keyX, keyY;
bool keyPressed;
float spin;   // grados que gira la vista en cada paso
std::vector<double> lateness;

// La curva del andador corta las esquinas, también con el camino de un click: se
// tolera rozar la casilla cerrada de al lado.
bool OnWall(float margin) {
    for (int i = 0; i < 9; ++i) {
        const int x = (int)((hero->Object.Position[0] + (i % 3 - 1) * margin) * 0.01f);
        const int y = (int)((hero->Object.Position[1] + (i / 3 - 1) * margin) * 0.01f);
        if (!(TerrainWall[y * 256 + x] & (4 | 8))) return false;
    }
    return true;
}

void Checks() {
    Require(!OnWall(25.0f), "el héroe pisa una pared");
    while (!turns.empty() && realTime - turns.front() > 2000) turns.erase(turns.begin());
    Require(turns.size() <= 6, "demasiados giros (0x18) en 2 s");
}

// Avanza hasta que la lógica del juego da un paso de 40 ms.
void Tick() {
    while (frameAcc < 40.0) {
        const double frame = minFrame + Random(maxFrame - minFrame + 1);
        frameAcc += frame;
        for (double left = frame; left > 0; ) {
            const double step = std::min(left, 4.0);
            left -= step; realTime += step; serverAcc += step;
            while (!wire.empty() && wire.front().at <= realTime) { server.Receive(wire.front()); wire.pop_front(); }
            while (!back.empty() && back.front().at <= realTime) {
                const Echo e = back.front(); back.pop_front();
                DirectWalk::Confirmed(e.x, e.y);
                if (hero->Movement == 0) { hero->PositionX = e.x; hero->PositionY = e.y; }   // NetRecv_10
            }
            if (serverAcc >= 100) { serverAcc -= 100; server.Move(); }
        }
    }
    frameAcc -= 40.0;
    if (spin != 0.0f) CameraAngle[2] = std::remainder(CameraAngle[2] + spin, 360.0f);
    Walker();
    DirectWalk::Tick(reinterpret_cast<unsigned char*>(hero), keyX, keyY, keyPressed);
    keyPressed = false;
    ++MouseUpdateTime;
    Checks();
}

void Hold(float x, float y) { keyPressed = keyPressed || (x != 0 || y != 0); keyX = x; keyY = y; }

// Suelta, y comprueba que pare enseguida y que el server quede en la misma casilla.
// Con la red irregular se puede perder el aviso: se le da tiempo a mandarlo de nuevo.
void ReleaseAndCheck(bool steady) {
    Hold(0, 0);
    while (hero->Movement != 0 && lastIsClick) Tick();   // el camino de un click sigue hasta el final
    const float x = hero->Object.Position[0], y = hero->Object.Position[1];
    const bool moving = hero->Movement != 0;
    int ticks = 0;
    while (hero->Movement != 0) { Tick(); Require(++ticks <= 24, "no para al soltar"); }
    const float dx = hero->Object.Position[0] - x, dy = hero->Object.Position[1] - y;
    Require(std::sqrt(dx * dx + dy * dy) <= 160.0f, "se pasa de largo al soltar");
    if (moving) Require(std::fabs(hero->Object.Position[0] - (TileX() + 0.5f) * 100.0f) < 0.01f
                     && std::fabs(hero->Object.Position[1] - (TileY() + 0.5f) * 100.0f) < 0.01f, "no para en el centro de una casilla");
    const int before = sent;
    for (int i = 0; i < 12 || !wire.empty(); ++i) Tick();
    for (int i = steady ? 45 : 90; i > 0; --i) Tick();   // el server termina su camino
    if (steady) Require(sent <= before + 1, "avisa más de una vez dónde paró");
    Require(hero->PositionX == TileX() && hero->PositionY == TileY(), "la casilla guardada no es la del héroe");
    Require(server.x == TileX() && server.y == TileY(), "el server quedó en otra casilla");
}

const float Keys[8][2] = { { 0, -1 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 } };

// Campo abierto: camina derecho y sin frenarse, a la velocidad del personaje.
void Straight() {
    scene = "campo abierto";
    std::memset(TerrainWall, 0, sizeof(TerrainWall));
    for (float s : { 12.0f, 15.0f, 16.0f })
        for (const auto& key : Keys) {
            speed = s; minFrame = 8; maxFrame = 24; latency = 40; jitter = 0;
            Start(128, 128, 7);
            Hold(key[0], key[1]);
            const float x = hero->Object.Position[0], y = hero->Object.Position[1];
            for (int i = 0; i < 200; ++i) Tick();
            const float dx = hero->Object.Position[0] - x, dy = hero->Object.Position[1] - y;
            Require(std::sqrt(dx * dx + dy * dy) > 0.93f * s * 199, "camina más lento que con el mouse");
            float right = (dx + dy) * 0.70710678f, down = (dx - dy) * 0.70710678f;   // cámara a -45
            const float k = std::sqrt(key[0] * key[0] + key[1] * key[1]), length = std::sqrt(dx * dx + dy * dy);
            Require((right * key[0] + down * key[1]) / (k * length) > 0.999f, "no va hacia ese lado de la pantalla");
            Require(sent <= std::sqrt(dx * dx + dy * dy) / 200 + 3, "manda tramos de más");   // uno cada dos casillas
            ReleaseAndCheck(true);
            Require(server.dropped == 0, "tramos a menos de 100 ms");
        }
}

// Con la cámara en cualquier ángulo la W va hacia donde se mira: derecho, de frente, a la
// velocidad de siempre, y sin que el server tenga que perdonar nada.
void AnyAngle() {
    scene = "cámara en cualquier ángulo";
    std::memset(TerrainWall, 0, sizeof(TerrainWall));
    minFrame = 8; maxFrame = 24; latency = 40; jitter = 0;
    float worst = 0.0f, sway = 0.0f, tilted = 0.0f;
    double lowest = 2000;
    for (float s : { 12.0f, 15.0f, 16.0f })
    for (int yaw = -180; yaw < 180; yaw += 5) {
        speed = s;
        CameraAngle[2] = (float)yaw;
        Start(128, 128, 17);
        Hold(0, -1);
        const float x = hero->Object.Position[0], y = hero->Object.Position[1], a = yaw * 0.017453292f;
        float before = 0.0f, eyeX = x, eyeY = y;
        for (int i = 0; i < 250; ++i) {
            Tick();
            const float dx = hero->Object.Position[0] - x, dy = hero->Object.Position[1] - y;
            const float ahead = dx * std::sin(a) + dy * std::cos(a), side = dx * std::cos(a) - dy * std::sin(a);
            worst = std::max(worst, std::fabs(side));
            Require(std::fabs(side) < 8.0f, "se aparta de donde se mira");
            if (i > 12) {
                const float off = Apart(hero->Object.Angle[2], 180.0f - yaw);
                tilted = std::max(tilted, off);
                Require(off < 12.0f, "camina de costado");
            }
            before = ahead;
            // La vista (FirstPerson::EndStep) va por la recta.
            float driftX, driftY;
            DirectWalk::Drift(driftX, driftY);
            eyeX += (hero->Object.Position[0] - driftX - eyeX) * 0.4f;
            eyeY += (hero->Object.Position[1] - driftY - eyeY) * 0.4f;
            sway = std::max(sway, std::fabs((eyeX - x) * std::cos(a) - (eyeY - y) * std::sin(a)));
            Require(sway < 6.0f, "la vista se balancea");
        }
        Require(before > 0.93f * speed * 249, "camina más lento que con el mouse");
        lowest = std::min(lowest, server.lowest);
        ReleaseAndCheck(true);
        Require(server.dropped == 0, "tramos a menos de 100 ms");
    }
    CameraAngle[2] = -45.0f;
    std::printf("DirectWalk: hacia cualquier ángulo se aparta %.2f casillas como mucho (la vista, %.2f), el cuerpo %.0f grados, y el saldo no baja de %.0f ms\n",
                worst * 0.01f, sway * 0.01f, tilted, lowest);
}

// Con la cámara de siempre los ocho lados pasan por el centro de cada casilla, y contra una
// pared también con cualquier otro ángulo.
void Centers() {
    scene = "de centro en centro";
    speed = 15.0f; minFrame = 8; maxFrame = 24; latency = 40; jitter = 0;
    const auto offCenter = [] {
        const float x = hero->Object.Position[0] * 0.01f - 0.5f, y = hero->Object.Position[1] * 0.01f - 0.5f;
        return std::min(std::fabs(x - std::round(x)), std::fabs(y - std::round(y))) * 100.0f;
    };
    std::memset(TerrainWall, 0, sizeof(TerrainWall));
    for (const auto& key : Keys) {
        if (key[0] == 0 || key[1] == 0) continue;            // en diagonal a las casillas
        Start(128, 128, 19);
        Hold(key[0], key[1]);
        for (int i = 0; i < 150; ++i) { Tick(); Require(offCenter() < 0.01f, "no va por el centro"); }
        ReleaseAndCheck(true);
    }
    // Un pasillo de una casilla a lo largo de x.
    std::memset(TerrainWall, 4, sizeof(TerrainWall));
    for (int x = 100; x < 220; ++x) TerrainWall[128 * 256 + x] = 0;
    for (int yaw = 60; yaw <= 120; yaw += 4) {
        CameraAngle[2] = (float)yaw;
        Start(104, 128, 19);
        Hold(0, -1);
        for (int i = 0; i < 200; ++i) { Tick(); Require(std::fabs(hero->Object.Position[1] - 12850.0f) < 0.01f, "se arrima a la pared"); }
        Require(hero->Object.Position[0] > 10450.0f + 0.9f * speed * 199, "se frena en el pasillo");
        ReleaseAndCheck(true);
    }
    CameraAngle[2] = -45.0f;
}

// Primera persona: caminar girando la vista sin parar.  Cada tramo nuevo le cuesta
// saldo al server.
void LookAround() {
    scene = "caminando y girando la vista";
    std::memset(TerrainWall, 0, sizeof(TerrainWall));
    minFrame = 8; maxFrame = 24; latency = 40; jitter = 0;
    double lowest = 2000;
    for (float s : { 12.0f, 15.0f, 16.0f })
        for (int rate : { 1, 2, 3, 4, 6, 9, 15, 30 })   // grados por paso de 40 ms
            for (int swing : { 0, 40, 90 }) {
                speed = s;
                CameraAngle[2] = 0.0f;
                Start(128, 128, 29);
                Hold(0, -1);
                float yaw = 0.0f, way = 1.0f;
                for (int i = 0; i < 600; ++i) {
                    yaw += rate * way;
                    if (swing && std::fabs(yaw) >= swing) way = yaw > 0 ? -1.0f : 1.0f;
                    CameraAngle[2] = std::remainder(yaw, 360.0f);
                    Tick();
                }
                lowest = std::min(lowest, server.lowest);
                ReleaseAndCheck(true);
                Require(server.dropped == 0, "tramos a menos de 100 ms");
            }
    CameraAngle[2] = -45.0f;
    std::printf("DirectWalk: girando la vista sin parar el saldo no baja de %.0f ms\n", lowest);
}

// Un toque corto es un paso de una casilla, siempre.
void Taps() {
    scene = "toques cortos";
    std::memset(TerrainWall, 0, sizeof(TerrainWall));
    speed = 15.0f; minFrame = 8; maxFrame = 24; latency = 40; jitter = 0;
    for (const auto& key : Keys)
        for (int ticks = 1; ticks <= 3; ++ticks) {
            Start(128, 128, 11);
            Hold(key[0], key[1]);
            for (int i = 0; i < ticks; ++i) Tick();
            ReleaseAndCheck(true);
            const int dx = TileX() - 128, dy = TileY() - 128;
            Require(std::max(std::abs(dx), std::abs(dy)) == 1, "un toque no es una casilla");
        }
}

// Cambio de lado en marcha: el cuerpo ya va para el otro lado en un rato corto.
void Turns() {
    scene = "cambio de lado";
    std::memset(TerrainWall, 0, sizeof(TerrainWall));
    speed = 15.0f; minFrame = 8; maxFrame = 24; latency = 40; jitter = 0;
    int worst = 0, total = 0, cases = 0;
    for (int from = 0; from < 8; ++from)
        for (int to = 0; to < 8; ++to)
            for (int phase = 0; phase < 9; ++phase) {
                if (from == to) continue;
                Start(128, 128, 13 + phase);
                Hold(Keys[from][0], Keys[from][1]);
                for (int i = 0; i < 20 + phase; ++i) Tick();
                Hold(Keys[to][0], Keys[to][1]);
                int ticks = 0;
                for (;;) {
                    const float x = hero->Object.Position[0], y = hero->Object.Position[1];
                    Tick();
                    const float dx = hero->Object.Position[0] - x, dy = hero->Object.Position[1] - y;
                    const float right = (dx + dy) * 0.70710678f, down = (dx - dy) * 0.70710678f;
                    const float k = std::sqrt(Keys[to][0] * Keys[to][0] + Keys[to][1] * Keys[to][1]);
                    if ((right * Keys[to][0] + down * Keys[to][1]) / k > 0.8f * speed) break;
                    Require(++ticks < 20, "tarda en cambiar de lado");
                }
                worst = std::max(worst, ticks);
                total += ticks + 1; ++cases;
                ReleaseAndCheck(true);
            }
    std::printf("DirectWalk: cambio de lado en %d ms de promedio, %d ms como mucho\n", total * 40 / cases, (worst + 1) * 40);
}

// La red se pone lenta de golpe: las respuestas llegan tarde y no por eso se manda
// de más (el server cobra cada inicio y se queda sin saldo).
void Slower() {
    scene = "red que se pone lenta";
    std::memset(TerrainWall, 0, sizeof(TerrainWall));
    speed = 16.0f; minFrame = 8; maxFrame = 24; jitter = 0;
    double lowest = 2000;
    for (double slow : { 120.0, 160.0, 220.0, 300.0, 400.0 }) {
        latency = 40;
        Start(40, 60, 23);
        Hold(1, 0);
        for (int i = 0; i < 400; ++i) { Tick(); if (i % 100 == 99) { Hold(i % 200 == 99 ? -1 : 1, 0); } }
        latency = slow;
        const int before = sent;
        for (int i = 0; i < 1000; ++i) { Tick(); if (i % 100 == 99) { Hold(i % 200 == 99 ? -1 : 1, 0); } }
        Require(sent - before <= 1000 * 16 / 200 + 24, "manda de más con la red lenta");
        lowest = std::min(lowest, server.lowest);
        ReleaseAndCheck(false);
    }
    std::printf("DirectWalk: con la red lenta el saldo no baja de %.0f ms\n", lowest);
}

// Mapas al azar con paredes, un jugador que aprieta cualquier cosa y clicks al piso
// en el medio.  bursty: la red junta y separa los paquetes.
void Play(int round, bool bursty) {
    scene = bursty ? "mapa con red irregular" : "mapa";
    static const float speeds[] = { 12.0f, 15.0f, 16.0f };
    speed = speeds[round % 3];
    unsigned s = 0x97C + round * 7919;
    seed = s;
    const int density = Random(4) * 7;   // 0, 7, 14 o 21 % de paredes
    for (int i = 0; i < 256 * 256; ++i) {
        const int tx = i % 256, ty = i / 256;
        const bool border = tx < 20 || ty < 20 || tx > 235 || ty > 235;
        TerrainWall[i] = border || Random(100) < density ? (Random(2) ? 4 : 8 | 4) : (BYTE)(Random(20) == 0 ? 0x20 : 0);
        if (round % 7 == 0 && !(TerrainWall[i] & 4)) TerrainWall[i] |= 1;   // zona segura
    }
    int x = 128, y = 128;
    TerrainWall[y * 256 + x] &= ~(4 | 8);
    CameraAngle[2] = round % 4 == 3 ? (float)(Random(360) - 180) : -45.0f;
    spin = round % 8 == 7 ? (Random(130) - 65) * 0.1f : 0.0f;
    minFrame = round % 5 == 0 ? 30 : 7;
    maxFrame = round % 5 == 0 ? 75 : 20;   // de 13 a 140 cuadros por segundo
    latency = 10 + Random(150);
    jitter = bursty ? 120 : 0;
    Start(x, y, s ^ 0x55AA);
    for (int part = 0; part < 60; ++part) {
        const int kind = Random(10);
        if (kind == 0 && realTime - lastClick > 150 && MouseUpdateTime >= MouseUpdateTimeMax && !DirectWalk::JustSent() && (hero->Movement == 0 || (hero->PathCurrent < hero->PathNum - 1))) {
            // Un click al piso: otro camino, con el mismo límite que el juego.
            Hold(0, 0);
            const Step d = Neighbors[Random(8)];
            int cx = hero->PositionX, cy = hero->PositionY, n = 1;
            if (std::abs(cx - TileX()) < 2 && std::abs(cy - TileY()) < 2) {
                BYTE px[15], py[15];
                px[0] = (BYTE)cx; py[0] = (BYTE)cy;
                while (n < 6 && !(TerrainWall[(cy + d.y) * 256 + cx + d.x] & (4 | 8))
                       && (d.x == 0 || d.y == 0 || !(TerrainWall[cy * 256 + cx + d.x] & 4) || !(TerrainWall[(cy + d.y) * 256 + cx] & 4))) {
                    cx += d.x; cy += d.y; px[n] = (BYTE)cx; py[n] = (BYTE)cy; ++n;
                }
                if (n > 1) {
                    std::memcpy(hero->PathX, px, n); std::memcpy(hero->PathY, py, n);
                    hero->PathCurrent = hero->PathSubstep = 0; hero->PathNum = (BYTE)n; hero->MovementType = 0;
                    hero->TargetX = (BYTE)(px[0] - d.x); hero->TargetY = (BYTE)(py[0] - d.y);
                    clicking = true;
                    Combat_SendMovePathPacket(hero, &hero->Object);
                    clicking = false;
                    lastClick = realTime;
                    MouseUpdateTime = 0;
                }
            }
            for (int i = Random(30); i > 0; --i) Tick();
        } else if (kind == 1) {
            const float a = Random(360) * 0.017453292f;   // palanca del mando
            Hold(std::cos(a), std::sin(a));
            for (int i = Random(40); i > 0; --i) Tick();
        } else if (kind == 2) {
            Hold(0, 0);
            for (int i = Random(12); i > 0; --i) Tick();
        } else {
            const auto& key = Keys[Random(8)];
            Hold(key[0], key[1]);
            for (int i = 1 + Random(Random(3) == 0 ? 60 : 9); i > 0; --i) Tick();
        }
    }
    ReleaseAndCheck(!bursty);
    spin = 0.0f;
    if (!bursty) Require(server.dropped == 0, "tramos a menos de 100 ms");
}

int main() {
    Straight();
    AnyAngle();
    Centers();
    LookAround();
    Taps();
    Turns();
    Slower();
    long received = 0, dropped = 0;
    int farthest = 0;
    double lowest = 2000;
    for (int round = 0; round < ROUNDS; ++round) {
        Play(round, false);
        farthest = std::max(farthest, server.farthest);
        lowest = std::min(lowest, server.lowest);
    }
    const double minutes = realTime / 60000;
    for (int round = 0; round < ROUNDS / 4; ++round) {
        Play(round, true);
        received += server.received; dropped += server.dropped;
    }
    std::printf("DirectWalk: %.0f minutos al azar sin rechazos (inicio a %d casillas o menos, saldo mínimo %.0f ms); "
                "con red irregular se pierden %ld de %ld tramos, también sin rechazos\n", minutes, farthest, lowest, dropped, received);
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    parser.add_argument("--rounds", type=int, default=400)
    args = parser.parse_args()

    def code(path):
        text = (ROOT / path).read_text(encoding="utf-8").replace("#pragma once", "")
        return re.sub(r'^#include "[^\n]*\n', "", text, flags=re.M)

    angles = read_source("src/scenes/Scene_CharSelect_Nav.cpp")
    path = read_source("src/game/path/Path_Legacy.cpp")
    source = "\n".join([
        code("src/game/core/WalkDirection.h"), FIXTURE, code("src/game/core/DirectWalk.h"),
        function(angles, "CreateAngle"), function(angles, "TurnAngle2"),
        function(path, "FarAngle"), function(path, "MovePath_IDA_0043EA20"),
        code("src/game/core/DirectWalk.cpp"),
        "using namespace WalkDirection;", MAIN.replace("ROUNDS", str(args.rounds))])
    with tempfile.TemporaryDirectory(prefix="mu-direct-walk-") as temp:
        print(build_and_run(Path(temp) / "current", source, args), end="")


if __name__ == "__main__":
    main()
