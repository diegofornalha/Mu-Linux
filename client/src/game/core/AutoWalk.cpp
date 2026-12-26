#include "stdafx.h"
#include "game/core/AutoWalk.h"
#include "game/core/FightRing.h"
#include "game/core/MapManager.h"
#include "globals.h"
#include "functions.h"
#include "platform/ITimer.h"
#include <queue>
#include <vector>
#include <stdlib.h>
#include <string.h>

CAutoWalk gAutoWalk;

namespace {
// Tramo que se le pide a Path_FindRoute.  El server avanza al personaje a su
// propio ritmo y sólo se resincroniza con el inicio de cada 0x10; el cliente
// camina un poco más rápido, así que la diferencia crece con el tramo.  Con 12
// casillas llegaba a 4-5 (la tolerancia es 4: MoveCheckTolerance) y el server
// devolvía al personaje a mitad de camino.  Con tramos de 6 y el siguiente
// pedido a 2 del final, se manda un 0x10 cada ~4 casillas, como al mantener el
// click al piso, y la diferencia queda en 1-2.
constexpr int SegmentLength = 6;
// Se pide el tramo siguiente cuando al actual le quedan estas casillas, así la
// caminata no se frena entre tramos.
constexpr int RefillAt = 2;
constexpr int MaxWalked = 4;
// El server descarta en silencio un 0x10 que llega a menos de 100 ms del
// anterior (CGMoveRecv, LastMoveTime).  Si se descarta un tramo, el cliente lo
// camina igual y el siguiente arranca lejos de la posición del server, que lo
// rechaza y devuelve al personaje.  Se deja margen sobre esos 100 ms.
constexpr unsigned int MinSendInterval = 200;

// La misma regla que el pathfinder (Path_Legacy.cpp, iWall = 2): el bit 0x20
// (ACTION) no bloquea; sólo se pasa con atributo 0 o 1 (zona segura).
bool Walkable(int x, int y)
{
    if (x < 0 || x > 255 || y < 0 || y > 255) return false;
    unsigned int a = TerrainWall[y * 256 + x];
    if (a & 0x20) a -= 0x20;
    return a < 2;
}

int TileOf(float pos) { return (int)(pos * 0.01f); }
}

bool CAutoWalk::BuildPath(int sx, int sy)
{
    // A* de 8 vecinos sobre el mapa entero, sin cortar esquinas (como PF_AStar).
    static unsigned char  cameDir[65536];
    static unsigned int   gScore[65536];
    static const int DX[8] = { 1, 1, 1, 0, -1, -1, -1,  0 };
    static const int DY[8] = {-1, 0, 1, 1,  1,  0, -1, -1 };
    static const int COST[8] = { 14, 10, 14, 10, 14, 10, 14, 10 };
    const int tx = m_TargetX, ty = m_TargetY;
    const FightRing::Detour ring(sx, sy, tx, ty);
    auto heuristic = [&](int x, int y) {
        const int dx = abs(x - tx), dy = abs(y - ty);
        const int lo = dx < dy ? dx : dy, hi = dx < dy ? dy : dx;
        return 14 * lo + 10 * (hi - lo);
    };
    memset(cameDir, 0xFF, sizeof(cameDir));
    for (unsigned int& g : gScore) g = 0xFFFFFFFFu;

    typedef std::pair<unsigned int, int> Node;   // (f, índice)
    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
    const int start = sy * 256 + sx, goal = ty * 256 + tx;
    gScore[start] = 0;
    cameDir[start] = 0xFE;
    open.push(Node((unsigned int)heuristic(sx, sy), start));
    bool found = false;
    while (!open.empty()) {
        const Node cur = open.top();
        open.pop();
        if (cur.second == goal) { found = true; break; }
        const int cx = cur.second & 0xFF, cy = cur.second >> 8;
        const unsigned int g = gScore[cur.second];
        if (cur.first > g + (unsigned int)heuristic(cx, cy)) continue;   // entrada vieja
        for (int d = 0; d < 8; ++d) {
            const int nx = cx + DX[d], ny = cy + DY[d];
            if (!Walkable(nx, ny) || ring.Closed(nx, ny)) continue;
            if ((d & 1) == 0 && !Walkable(cx + DX[d], cy) && !Walkable(cx, cy + DY[d])) continue;
            const int n = ny * 256 + nx;
            const unsigned int ng = g + COST[d];
            if (ng >= gScore[n]) continue;
            gScore[n] = ng;
            cameDir[n] = (unsigned char)d;
            open.push(Node(ng + (unsigned int)heuristic(nx, ny), n));
        }
    }
    if (!found) return false;

    // De atrás para adelante y después se da vuelta.
    int count = 0;
    for (int idx = goal; idx != start && count < 65536;) {
        m_PathX[count] = (unsigned char)(idx & 0xFF);
        m_PathY[count] = (unsigned char)(idx >> 8);
        ++count;
        const unsigned char d = cameDir[idx];
        if (d > 7) return false;
        idx = ((idx >> 8) - DY[d]) * 256 + ((idx & 0xFF) - DX[d]);
    }
    for (int i = 0, j = count - 1; i < j; ++i, --j) {
        unsigned char t = m_PathX[i]; m_PathX[i] = m_PathX[j]; m_PathX[j] = t;
        t = m_PathY[i]; m_PathY[i] = m_PathY[j]; m_PathY[j] = t;
    }
    m_Count = count;
    m_Index = 0;
    return count > 0;
}

bool CAutoWalk::Start(int x, int y)
{
    m_Active = false;
    if (!Hero || SceneFlag != 5 || !Walkable(x, y)) return false;
    const CHARACTER* hero = AsCharacter(Hero);
    const int sx = TileOf(hero->Object.Position[0]), sy = TileOf(hero->Object.Position[1]);
    if (sx == x && sy == y) return false;
    m_TargetX = x;
    m_TargetY = y;
    if (!BuildPath(sx, sy)) return false;
    m_World = gMapManager.GetCurrentMap();
    m_LastSend = Platform::GetTimer().Ticks();   // el primer click del doble ya mandó un 0x10
    m_Retries = 0;
    m_Active = true;
    return true;
}

void CAutoWalk::Tick()
{
    if (!m_Active) return;
    if (!Hero || SceneFlag != 5 || gMapManager.GetCurrentMap() != m_World) { m_Active = false; return; }
    unsigned char* ent = (unsigned char*)Hero;
    CHARACTER* hero = AsCharacter(ent);
    if (hero->Dead != 0 || EditFlag != 0) { m_Active = false; return; }

    const int hx = TileOf(hero->Object.Position[0]), hy = TileOf(hero->Object.Position[1]);
    if (hx == m_TargetX && hy == m_TargetY) { m_Active = false; return; }

    if (Platform::GetTimer().Ticks() - m_LastSend < MinSendInterval) return;

    // Mientras camina, el tramo siguiente se pide recién cuando al actual le
    // quedan pocas casillas, y sólo si la casilla de arranque guardada sigue
    // cerca del héroe (el mismo gate que el click al piso).
    if (hero->Movement != 0) {
        // También cuando ya caminó MaxWalked casillas del tramo: si Path_FindRoute
        // rodeó algo (un monstruo en el camino) el tramo sale más largo y la
        // diferencia con el server volvía a pasar la tolerancia.
        if ((int)hero->PathNum - (int)hero->PathCurrent > RefillAt &&
            (int)hero->PathCurrent < MaxWalked) return;
        if (abs(hero->PositionX - hx) >= 2 || abs(hero->PositionY - hy) >= 2) return;
    }

    // Casilla de la ruta más cercana al héroe, buscando hacia adelante.
    int best = m_Index, bestDist = 0x7FFFFFFF;
    const int limit = m_Index + 40 < m_Count ? m_Index + 40 : m_Count;
    for (int i = m_Index; i < limit; ++i) {
        const int d = abs(m_PathX[i] - hx) + abs(m_PathY[i] - hy);
        if (d < bestDist) { bestDist = d; best = i; }
    }
    // Lejos de la ruta (lo empujaron, lo frenó un monstruo): se recalcula.
    if (bestDist > 3) {
        if (++m_Retries > 3 || !BuildPath(hx, hy)) { m_Active = false; return; }
        best = 0;
    }
    m_Index = best;

    // Desde la casilla guardada, como el click al piso y el joystick.
    const int srcX = hero->PositionX, srcY = hero->PositionY;
    unsigned char* path = FieldAddress(ent, &hero->PathCurrent);
    for (int step = SegmentLength; step >= 1; --step) {
        const int i = best + step < m_Count ? best + step : m_Count - 1;
        const int tx = m_PathX[i], ty = m_PathY[i];
        if (tx == srcX && ty == srcY) continue;
        if ((char)Path_FindRoute(srcX, srcY, tx, ty, path, 0.0f) == 0) continue;
        ::TargetX = (DWORD)tx;
        ::TargetY = (DWORD)ty;
        hero->MovementType = 0;
        Combat_SendMovePathPacket(hero, AsObject(ent));
        m_Retries = 0;
        m_LastSend = Platform::GetTimer().Ticks();
        return;
    }
    // Ningún tramo sirvió (algo bloquea la ruta): se recalcula desde acá.
    if (++m_Retries > 3 || !BuildPath(hx, hy)) { m_Active = false; return; }
}
