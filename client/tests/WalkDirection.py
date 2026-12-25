#!/usr/bin/env python3
"""Caminar con el teclado o la palanca: direcciones de pantalla y tramos.

Compila src/game/core/WalkDirection.h tal cual. Comprueba que cada dirección se
vea en la pantalla hacia ese lado con la cámara en cualquier ángulo, que con la
del 0.97k las cuentas de IDA den lo mismo que siempre, y que un tramo no pise una
casilla cerrada ni aleje al héroe de donde se lo empuja. Caminando mucho hacia
cualquier ángulo no se tiene que apartar de la recta.
"""
import argparse
from pathlib import Path
import tempfile

from SceneObjectPointer import ROOT, build_and_run

MAIN = r'''
#include <cstdio>
#include <cstdlib>
void Require(bool ok, const char* what) { if (!ok) { std::printf("FALLA: %s\n", what); std::exit(1); } }
using namespace WalkDirection;

// Hacia dónde se mueve en la pantalla (derecha y abajo) quien avanza por el mundo
// mirando a `facing`: la vista gira el mundo CameraAngle[2] alrededor del eje z.
void Seen(float facing, float yaw, float& right, float& down)
{
    const float f = facing * 0.017453292f, a = yaw * 0.017453292f;
    const float x = std::sin(f), y = -std::cos(f);
    right = x * std::cos(a) - y * std::sin(a);
    down = -(x * std::sin(a) + y * std::cos(a));
}

int Screen()
{
    int directions = 0;
    for (int yaw = -720; yaw <= 720; yaw += 7)
        for (int i = 0; i < 64; ++i) {
            const float angle = i * 0.09817477f, x = std::cos(angle), y = std::sin(angle);
            float right, down;
            const float facing = OnScreen(x * 0.7f, y * 0.7f, (float)yaw);
            Require(facing >= 0.0f && facing < 360.0f, "facing fuera de rango");
            Seen(facing, (float)yaw, right, down);
            ++directions;
            Require(std::fabs(right - x) < 0.001f && std::fabs(down - y) < 0.001f, "no va hacia ese lado de la pantalla");
        }
    // Los pasos se compensan: a media casilla de la recta como mucho.
    for (float facing = 0.0f; facing < 360.0f; facing += 0.5f) {
        const float f = facing * 0.017453292f;
        float side = 0.0f;
        int x = 0, y = 0;
        for (int i = 0; i < 60; ++i) {
            const Step d = Along(facing, side);
            Require(Apart(AngleOf((float)d.x, (float)d.y), facing) < 45.01f, "un paso hacia otro lado");
            x += d.x;
            y += d.y;
            Require(std::fabs(x * std::cos(f) + y * std::sin(f) - side) < 0.01f && std::fabs(side) < 0.51f, "se aparta de la recta");
        }
        const Step n = Neighbor(facing);
        Require(Apart(AngleOf((float)n.x, (float)n.y), facing) <= 22.5f, "vecina hacia otro lado");
    }
    return directions;
}

// WASD con la cámara del 0.97k, y las cuentas de IDA.
void Original()
{
    struct Keys { float x, y; Step step; };
    const Keys keys[] = {
        { 0, -1, { -1, 1 } }, { 0, 1, { 1, -1 } }, { 1, 0, { 1, 1 } }, { -1, 0, { -1, -1 } },
        { 1, -1, { 0, 1 } }, { -1, -1, { -1, 0 } }, { 1, 1, { 1, 0 } }, { -1, 1, { 0, -1 } } };
    for (const Keys& k : keys) {
        const float facing = OnScreen(k.x, k.y, -45.0f);
        Require(Neighbor(facing) == k.step, "WASD con la cámara normal");
        float side = 0.0f;
        for (int i = 0; i < 50; ++i) Require(Along(facing, side) == k.step, "tramo de WASD");
    }
    for (int angle = 0; angle < 360; ++angle) {
        Require(TowardCursor(angle, -45.0f) == (405 - angle) % 360, "el 405 de IDA");
        Require((angle + HeadOffset(-45.0f)) % 360 == (angle + 315) % 360, "el 315 de IDA");
    }
    for (int i = 0; i < 8; ++i)
        for (int j = -4; j <= 4; ++j) Require(Turned(Neighbors[i], j) == Neighbors[(i + j + 8) & 7], "Turned");
}

// Mapas al azar: el camino empieza en el héroe, va casilla por casilla por lo
// abierto, no se mete entre dos cerradas y nunca retrocede.
int Routes()
{
    static bool closed[256][256];
    unsigned seed = 0x97C;
    const auto random = [&seed] { seed = seed * 1103515245u + 12345u; return (seed >> 16) & 0x7FFF; };
    int full = 0, slid = 0, blocked = 0;
    for (int round = 0; round < 4000; ++round) {
        const int density = round % 5;
        const int x = random() % 256, y = random() % 256;
        const auto inside = [&](int tx, int ty) { return std::abs(tx - x) < 8 && std::abs(ty - y) < 8; };
        for (int ty = y - 7; ty <= y + 7; ++ty)
            for (int tx = x - 7; tx <= x + 7; ++tx)
                if (tx >= 0 && ty >= 0 && tx < 256 && ty < 256) closed[ty][tx] = (int)(random() % 10) < density * 2;
        closed[y][x] = (round & 1) != 0;   // también se sale de una casilla cerrada
        const auto open = [&](int tx, int ty) {
            Require(inside(tx, ty) && tx >= 0 && ty >= 0 && tx < 256 && ty < 256, "mira fuera del mapa");
            return !closed[ty][tx];
        };
        for (int i = 0; i < 16; ++i) {
            const float facing = i % 2 ? (float)(random() % 360) : i / 2 * 45.0f, f = facing * 0.017453292f;
            const float side = i % 2 ? (random() % 100) * 0.01f - 0.5f : 0.0f;
            unsigned char px[1 + Length], py[1 + Length];
            float sides[1 + Length];
            const int count = Route(x, y, facing, side, open, px, py, sides);
            Require(count >= 1 && count <= 1 + Length && px[0] == x && py[0] == y && sides[0] == side, "largo o salida");
            float before = 0.0f;
            for (int k = 1; k < count; ++k) {
                const int dx = px[k] - px[k - 1], dy = py[k] - py[k - 1];
                Require(std::abs(dx) <= 1 && std::abs(dy) <= 1 && (dx || dy), "salta casillas");
                Require(!closed[py[k]][px[k]], "pisa una pared");
                if (dx && dy)
                    Require(!closed[py[k - 1]][px[k]] || !closed[py[k]][px[k - 1]], "pasa entre dos paredes");
                const float along = (px[k] - x) * std::sin(f) - (py[k] - y) * std::cos(f);
                Require(along > before + 0.25f, "retrocede o se queda");
                Require(std::fabs(sides[k]) < 1.01f, "side");
                before = along;
            }
            float free = side;
            int endX = x, endY = y;
            for (int k = 0; k < Length; ++k) { const Step step = Along(facing, free); endX += step.x; endY += step.y; }
            if (count == 1) ++blocked;
            else if (px[count - 1] == endX && py[count - 1] == endY) ++full;
            else ++slid;
        }
    }
    Require(full > 1000 && slid > 1000 && blocked > 1000, "faltan casos");

    // Pared recta: se desliza por ella hacia el lado abierto, sin quedarse.
    const auto wall = [](int tx, int ty) { return ty > 100 && !(tx == 99 && ty == 101); };
    unsigned char px[1 + Length], py[1 + Length];
    float sides[1 + Length];
    for (const float facing : { 45.0f, 30.0f, 20.0f }) {   // hacia (+1, -1), y casi de frente
        const int count = Route(100, 101, facing, 0.0f, wall, px, py, sides);
        Require(count == 1 + Length && px[count - 1] == 103 && py[count - 1] == 101, "deslizarse por la pared");
    }
    for (const float facing : { 0.0f, 10.0f, 350.0f })
        Require(Route(100, 101, facing, 0.0f, wall, px, py, sides) == 1, "de frente a la pared no camina");
    return full + slid + blocked;
}

int main()
{
    const int directions = Screen();
    Original();
    const int routes = Routes();
    std::printf("WalkDirection: %d direcciones de pantalla, cuentas de IDA y %d tramos OK\n", directions, routes);
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    args = parser.parse_args()
    header = (ROOT / "src/game/core/WalkDirection.h").read_text(encoding="utf-8").replace("#pragma once", "")
    with tempfile.TemporaryDirectory(prefix="mu-walk-direction-") as temp:
        print(build_and_run(Path(temp) / "current", header + MAIN, args), end="")


if __name__ == "__main__":
    main()
