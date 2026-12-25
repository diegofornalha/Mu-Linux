#include "stdafx.h"
#include "game/core/DirectWalk.h"
#include "game/core/WalkDirection.h"
#include "game/core/MapManager.h"
#include "game/combat/SkillToggle.h"
#include "render/FirstPerson.h"
#include "platform/ITimer.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"
#include <iterator>
#include <string.h>

using WalkDirection::Step;

namespace
{
// El server descarta en silencio un 0x10 que llega a menos de 100 ms del anterior
// (CGMoveRecv, LastMoveTime).  Con la red irregular la espera crece hasta MaxExtraMs.
constexpr DWORD MinSendMs = 140, MaxExtraMs = 120;
// Con más de 15 giros (0x18) en 2 s el server desconecta (HackPacketCheck.txt).
constexpr DWORD MinTurnMs = 400;
// Un giro menor (de la palanca, o de la vista en primera persona) no corta el tramo
// en curso: lo sigue el próximo.
constexpr float KeepDirection = 16.0f;

struct
{
    // Último tramo mandado, para saber si el camino del héroe sigue siendo ese o
    // ya es otro (un click, un ataque, la caminata del mapa).
    bool active = false;
    bool fromStanding = false;
    float facing = 0.0f, stick = 0.0f;   // en el mundo, y la que se pidió en la pantalla
    int  count = 0;
    BYTE x[15] = {}, y[15] = {};
    float side[15] = {};         // WalkDirection::Along, en cada casilla
    float offX[15] = {}, offY[15] = {};   // del centro de cada una a la recta (OntoLine)
    // Stopping: se soltó y falta avisarle al server en qué casilla para.
    enum { Walking, Stopping, Stopped } phase = Walking;
    int  stopX = 0, stopY = 0;
} s_walk;

// Camino de otro (un click, un ataque) y por dónde iba.
struct { BYTE current = 0, substep = 0, count = 0, x[15] = {}, y[15] = {}; } s_other;

// El server contesta cada 0x10 que acepta con la última casilla del camino
// (Confirmed).  Si no contesta es que lo descartó: con la red irregular dos
// llegan casi juntos aunque hayan salido separados.  Se mide cuánto tarda la
// respuesta y cuánto varía, en ms.  Se recuerdan los últimos: si la red se pone lenta,
// la respuesta llega cuando ya se mandó otro, y hay que enterarse de cuánto tardó.
struct Sent { bool waiting = false; int x = 0, y = 0; DWORD since = 0; } s_sent[4];
int   s_newest = 0;
float s_roundTrip = 100.0f, s_unsteady = 10.0f;

// El server cobra 250 ms por casilla y fía hasta 2 s: pasado eso devuelve al héroe atrás.
// Dando vueltas en redondo por la recta se va por adentro de las casillas, y se pasan más
// rápido que eso.  Lo que queda se lleva acá, y si baja se va por el centro (PutOnLine).
constexpr float TileMs = 250.0f, MaxCreditMs = 2000.0f, LineCreditMs = 1500.0f;
struct { float left = MaxCreditMs; DWORD since = 0; int x = 0, y = 0; } s_credit;

DWORD s_lastSend = 0;            // último tramo
DWORD s_lastTurn = 0;
int   s_map = -1;
bool  s_wanted = false;
// No se puede caminar (Chaos Machine con items): se avisa una vez por apretón.
bool  s_refused = false;
// Orden del mouse (monstruo, NPC, item) que apareció con la dirección ya apretada.
unsigned s_order = 0;
bool  s_orderFirst = false;

DWORD Now() { return Platform::GetTimer().Ticks(); }
// El último tramo o aviso sigue sin respuesta, y ya tendría que haber llegado.
bool IsLost()
{
    const Sent& last = s_sent[s_newest];
    return last.waiting && (float)(Now() - last.since) > 200.0f + s_roundTrip + 4.0f * s_unsteady;
}
void ForgetAnswers() { for (Sent& sent : s_sent) sent.waiting = false; }

bool OwnsPath(const CHARACTER* hero)
{
    return s_walk.active && hero->Movement != 0 && hero->PathNum == s_walk.count
        && memcmp(hero->PathX, s_walk.x, s_walk.count) == 0
        && memcmp(hero->PathY, s_walk.y, s_walk.count) == 0;
}

void CountTiles(const CHARACTER* hero)
{
    const int x = abs(hero->PositionX - s_credit.x), y = abs(hero->PositionY - s_credit.y), tiles = x > y ? x : y;
    s_credit.left += (float)(Now() - s_credit.since);
    if (tiles > 4 || s_credit.left > MaxCreditMs) s_credit.left = MaxCreditMs;
    if (tiles <= 4) s_credit.left -= tiles * TileMs;
    s_credit.since = Now();
    s_credit.x = hero->PositionX;
    s_credit.y = hero->PositionY;
}

// Mira el camino de otro que está en curso.  Uno nuevo es un paquete recién mandado, y
// le dice al server dónde está el héroe.
void WatchOther(const CHARACTER* hero)
{
    const bool same = hero->PathNum == s_other.count
        && memcmp(hero->PathX, s_other.x, s_other.count) == 0
        && memcmp(hero->PathY, s_other.y, s_other.count) == 0
        && hero->PathCurrent * 4 + hero->PathSubstep >= s_other.current * 4 + s_other.substep;
    s_other.current = hero->PathCurrent;
    s_other.substep = hero->PathSubstep;
    if (same) return;
    s_other.count = hero->PathNum;
    memcpy(s_other.x, hero->PathX, sizeof(s_other.x));
    memcpy(s_other.y, hero->PathY, sizeof(s_other.y));
    ForgetAnswers();
}

// La regla numérica del A* del juego (Path_Legacy.cpp): el bit 0x20 no cierra, y
// en zona segura se pasa entre los personajes parados.  MoveCharactersClient marca en
// cada paso (bit 2) la casilla de cada personaje, también la del héroe: a él no lo frena.
bool CanStep(int fromX, int fromY, int x, int y)
{
    const CHARACTER* hero = AsCharacter(Hero);
    int attr = TerrainWall[y * 256 + x];
    const int from = TerrainWall[fromY * 256 + fromX];
    if (x == hero->PositionX && y == hero->PositionY) attr &= ~2;
    return ((attr & 0x20) ? attr - 0x20 : attr) < (((attr | from) & 1) ? 4 : 2);
}

// Una pared o un hueco.  Al lado de otro personaje se sigue por la recta.
bool IsWall(int x, int y) { return (TerrainWall[(y & 255) * 256 + (x & 255)] & ~(0x20 | 2 | 1)) != 0; }

float CenterOf(int tile) { return (tile + 0.5f) * 100.0f; }

// Las mismas trabas que el click al mundo (IDA 0x004ACEF0 L613-625): golpeado,
// teletransportándose o en medio de un ataque.  Volar y los gestos no traban.
bool IsBusy(const CHARACTER* hero)
{
    const BYTE action = hero->Object.CurrentAction, teleport = hero->Object.Teleport;
    if (action == 0x82 || teleport == 1 || teleport == 2 || hero->Object.Alpha < 0.7f) return true;
    return DirectWalk::IsAttack(action);
}

// Entre qué casillas está: `behind` es la que deja (o la primera del camino, si
// todavía no llegó) y `ahead` la que pisa ahora.  progress: 0 en una, 1 en la otra.
struct Place { int behindX, behindY, aheadX, aheadY; float progress; };
Place Locate(const CHARACTER* hero)
{
    Place p{ hero->PositionX, hero->PositionY, hero->PositionX, hero->PositionY, 0.0f };
    if (hero->Movement == 0) {
        // El eco del último 0x10 puede dejar la casilla guardada en el destino de
        // un camino que se cortó: parado, vale la posición real.
        p.behindX = p.aheadX = (int)(hero->Object.Position[0] * 0.01f);
        p.behindY = p.aheadY = (int)(hero->Object.Position[1] * 0.01f);
        return p;
    }
    if (hero->PathCurrent >= hero->PathNum) return p;
    p.behindX = hero->PathX[hero->PathCurrent];
    p.behindY = hero->PathY[hero->PathCurrent];
    float fromX = CenterOf(p.behindX), fromY = CenterOf(p.behindY), toX = CenterOf(p.aheadX), toY = CenterOf(p.aheadY);
    DirectWalk::OntoLine(hero->PathCurrent, fromX, fromY);
    DirectWalk::OntoLine(hero->PathCurrent + 1, toX, toY);
    const float dx = toX - fromX, dy = toY - fromY, length2 = dx * dx + dy * dy;
    if (length2 > 0.0f)
        p.progress = ((hero->Object.Position[0] - fromX) * dx + (hero->Object.Position[1] - fromY) * dy) / length2;
    return p;
}

// Manda el camino del héroe mirando hacia `step`: el primer paso del 0x10 lleva la
// dirección en la que los demás lo ven quedar cuando llega, y
// Combat_SendMovePathPacket la saca de TargetX/TargetY.  También deja puesta la
// espera por ticks del click al piso; el click que venga detrás de un tramo espera
// JustSent(), que mide la del server.
bool SendPath(unsigned char* ent, Step step)
{
    CHARACTER* hero = AsCharacter(ent);
    hero->TargetX = (BYTE)(hero->PathX[0] - step.x);
    hero->TargetY = (BYTE)(hero->PathY[0] - step.y);
    const DWORD clickWait = MouseUpdateTimeMax;
    Combat_SendMovePathPacket(hero, AsObject(ent));
    MouseUpdateTimeMax = clickWait;
    if (hero->PathNum == 0) return false;   // Chaos Machine con items
    s_lastSend = Now();
    s_newest = (s_newest + 1) % (int)std::size(s_sent);
    s_sent[s_newest] = { true, hero->PathX[hero->PathNum - 1], hero->PathY[hero->PathNum - 1], s_lastSend };
    return true;
}

// De cada casilla del tramo a la recta.  Al lado de una pared se va por el centro: la
// recta la rozaría, y contra ella el héroe se desliza.  También si falta saldo.
void PutOnLine(float facing)
{
    const float angle = facing * 0.017453292f, rightX = cosf(angle), rightY = sinf(angle);
    for (int i = 0; i < s_walk.count; ++i) {
        const int x = s_walk.x[i], y = s_walk.y[i];
        const float offX = s_walk.side[i] * -100.0f * rightX, offY = s_walk.side[i] * -100.0f * rightY;
        const int besideX = offX > 1.0f ? x + 1 : offX < -1.0f ? x - 1 : x;
        const int besideY = offY > 1.0f ? y + 1 : offY < -1.0f ? y - 1 : y;
        const bool open = (besideX != x || besideY != y) && s_credit.left > LineCreditMs
            && !IsWall(besideX, y) && !IsWall(x, besideY) && !IsWall(besideX, besideY);
        s_walk.offX[i] = open ? offX : 0.0f;
        s_walk.offY[i] = open ? offY : 0.0f;
    }
}

// substep: por dónde entra al tramo (ver Advance).
void Send(unsigned char* ent, float facing, float stick, int count, const BYTE* x, const BYTE* y, const float* side, BYTE substep)
{
    CHARACTER* hero = AsCharacter(ent);
    const bool standing = hero->Movement == 0;
    memcpy(hero->PathX, x, count);
    memcpy(hero->PathY, y, count);
    hero->PathCurrent = 0;
    hero->PathSubstep = substep;
    hero->PathNum = (BYTE)count;
    hero->PositionX = x[1];              // lo que hace MovePath en el subpaso 0
    hero->PositionY = y[1];
    hero->MovementType = 0;
    TargetX = x[count - 1];
    TargetY = y[count - 1];
    if (!SendPath(ent, { x[count - 1] - x[count - 2], y[count - 1] - y[count - 2] })) { s_refused = true; return; }

    s_walk.active = true;
    s_walk.fromStanding = standing;
    s_walk.facing = facing;
    s_walk.stick = stick;
    s_walk.count = count;
    memcpy(s_walk.x, x, count);
    memcpy(s_walk.y, y, count);
    memcpy(s_walk.side, side, count * sizeof(*side));
    PutOnLine(facing);
    s_walk.phase = s_walk.Walking;
}

// Corta el camino en la casilla a la que está entrando.
void BeginStop(CHARACTER* hero)
{
    if (s_walk.phase != s_walk.Walking) return;
    const Place p = Locate(hero);
    int last = hero->PathCurrent;
    // Un toque corto es un paso entero, aunque recién esté saliendo.
    const bool leaving = p.progress > 0.1f || (s_walk.fromStanding && last == 0);
    if (leaving && last + 1 < hero->PathNum) {
        ++last;
    } else {
        // Justo sobre el centro, o llegando a la primera: queda ahí.  El último
        // subpaso va derecho al centro.
        hero->PathSubstep = 3;
        hero->PositionX = p.behindX;
        hero->PositionY = p.behindY;
    }
    hero->PathNum = (BYTE)(last + 1);
    s_walk.count = last + 1;
    s_walk.phase = s_walk.Stopping;
    s_walk.stopX = hero->PathX[last];
    s_walk.stopY = hero->PathY[last];
}

// Un camino de una sola casilla: el server deja al personaje parado ahí.  El del
// héroe no se toca.
void SendStop(unsigned char* ent)
{
    CHARACTER* hero = AsCharacter(ent);
    s_walk.phase = s_walk.Stopped;
    if (fabsf(hero->Object.Position[0] - CenterOf(s_walk.stopX)) > 250.0f ||
        fabsf(hero->Object.Position[1] - CenterOf(s_walk.stopY)) > 250.0f)
        return;
    BYTE path[3 + sizeof(hero->PathX) + sizeof(hero->PathY)];
    static_assert(offsetof(CHARACTER, PathY) + sizeof(hero->PathY) - offsetof(CHARACTER, PathCurrent) == sizeof(path));
    memcpy(path, &hero->PathCurrent, sizeof(path));
    const BYTE movement = hero->Movement;
    hero->PathNum = 1;
    hero->PathX[0] = (BYTE)s_walk.stopX;
    hero->PathY[0] = (BYTE)s_walk.stopY;
    SendPath(ent, WalkDirection::Neighbor(hero->Object.Angle[2]));
    memcpy(&hero->PathCurrent, path, sizeof(path));
    hero->Movement = movement;
}

// Contra una pared el héroe gira igual hacia donde se lo empuja, con el mismo
// aviso que el giro hacia el mouse (Player_ProcessInput).
void TurnBody(CHARACTER* hero, float facing)
{
    const BYTE action = hero->Object.CurrentAction;
    if (action < 1 || action > 12 || hero->SkillStage) return;
    const auto octant = [](float angle) { return (int)((angle + 22.5f) * 0.022222223f + 1.0f) & 7; };
    if (octant(hero->Object.Angle[2]) == octant(facing) || Now() - s_lastTurn < MinTurnMs) return;
    s_lastTurn = Now();
    hero->Object.Angle[2] = facing;
    const BYTE packet[5] = { 0xC1, 0x05, 0x18, (BYTE)octant(facing), 102 };
    gNetwork.SendC1(packet, sizeof(packet));
}

// true si el camino del héroe es una orden del mouse que apareció con la dirección
// ya apretada: es más nueva, así que se cumple y después se sigue caminando.
bool OrderComesFirst(const CHARACTER* hero, bool owned, bool pressed)
{
    unsigned order = 0;
    if (!owned && hero->Movement != 0 && hero->MovementType != 0 && hero->PathNum > 0) {
        const int last = hero->PathNum - 1;
        order = 1u << 31 | (unsigned)hero->MovementType << 24 | (unsigned)hero->PathNum << 16
              | (unsigned)hero->PathX[last] << 8 | hero->PathY[last];
    }
    if (order && order != s_order) s_orderFirst = true;
    if (!order || pressed) s_orderFirst = false;
    s_order = order;
    return s_orderFirst;
}

// Busca el tramo siguiente y lo manda si hace falta.  stick: la dirección pedida, en la
// pantalla.  again: el último no llegó.
void Advance(unsigned char* ent, CHARACTER* hero, bool owned, float facing, float stick, bool again)
{
    const bool walking = owned && s_walk.phase == s_walk.Walking;
    const bool sameWay = walking && WalkDirection::Apart(s_walk.facing, facing) < KeepDirection;
    // Casillas que le quedan al tramo después de la que está pisando.
    const int left = hero->PathNum - 1 - hero->PathCurrent;
    if (sameWay && left > 1 && !again) return;

    const Place p = Locate(hero);
    // Siguiendo derecho sale de la casilla que está pisando; para doblar, de la que
    // tiene más cerca.
    const bool fromBehind = p.progress <= (sameWay ? 0.2f : 0.5f);
    // Girando la vista la dirección cambia todo el tiempo, y cada tramo le cuesta al
    // server: se dobla una vez por casilla, al llegar.  Por las teclas, enseguida.
    if (walking && !sameWay && !again && (p.progress > 0.2f || hero->PathCurrent == 0)
        && WalkDirection::Apart(s_walk.stick, stick) < KeepDirection)
        return;
    const int startX = fromBehind ? p.behindX : p.aheadX, startY = fromBehind ? p.behindY : p.aheadY;
    // Sigue por la misma recta, o por la que pasa por donde iba.
    const int start = hero->PathCurrent + (fromBehind ? 0 : 1);
    const float startSide = walking && start < s_walk.count
        ? s_walk.side[start] * cosf((facing - s_walk.facing) * 0.017453292f) : 0.0f;
    BYTE x[1 + WalkDirection::Length], y[1 + WalkDirection::Length];
    float side[1 + WalkDirection::Length];
    const int count = WalkDirection::Route(startX, startY, facing, startSide,
        [&](int tx, int ty) { return CanStep(startX, startY, tx, ty); }, x, y, side);
    if (count <= 1) {
        if (hero->Movement == 0) TurnBody(hero, facing);
        else if (owned) BeginStop(hero);
        return;
    }
    // Con la misma dirección sólo sirve si llega más lejos (hay una pared).
    if (sameWay && !again && count - 1 <= (fromBehind ? left : left - 1)) return;
    // Doblando en marcha va derecho hacia la primera casilla nueva (el tercero de los
    // cuatro subpasos), sin pasar antes por el centro de la vieja: responde enseguida.
    // Siguiendo derecho no vuelve al primero si ya lo pasó.
    const BYTE substep = hero->Movement == 0 ? 0 : !sameWay ? 2 : fromBehind && p.progress > 0.05f ? 1 : 0;
    if (gNetwork.MoveReady()) Send(ent, facing, stick, count, x, y, side, substep);
}
}

bool DirectWalk::Wanted() { return s_wanted; }

bool DirectWalk::IsAttack(unsigned char action)
{
    return action >= 0x22 && action <= 0x5B
        && !(action >= 0x4C && action <= 0x50) && !(action >= 68 && action <= 73);
}

bool DirectWalk::JustSent() { return Now() - s_lastSend < MoveGap(); }

DWORD DirectWalk::MoveGap()
{
    const float extra = s_unsteady * 2.0f;
    return MinSendMs + (extra < MaxExtraMs ? (DWORD)extra : MaxExtraMs);
}

void DirectWalk::OntoLine(int point, float& x, float& y)
{
    const CHARACTER* hero = AsCharacter(Hero);
    if (point < 0 || point >= s_walk.count || !OwnsPath(hero)) return;
    // Yendo ya hacia la última, para en el centro.
    if (point == s_walk.count - 1 && hero->PathCurrent >= point - 1) return;
    x += s_walk.offX[point];
    y += s_walk.offY[point];
}

void DirectWalk::Drift(float& x, float& y)
{
    x = y = 0.0f;
    if (!Hero || s_walk.phase != s_walk.Walking) return;
    const CHARACTER* hero = AsCharacter(Hero);
    if (!OwnsPath(hero) || hero->PathCurrent + 1 >= s_walk.count) return;
    const float angle = s_walk.facing * 0.017453292f, rightX = cosf(angle), rightY = sinf(angle);
    const auto line = [&](int i) {
        return CenterOf(s_walk.x[i]) * rightX + CenterOf(s_walk.y[i]) * rightY - s_walk.side[i] * 100.0f;
    };
    const float here = line(hero->PathCurrent);
    if (fabsf(line(hero->PathCurrent + 1) - here) > 1.0f) return;   // se desliza por una pared
    float side = hero->Object.Position[0] * rightX + hero->Object.Position[1] * rightY - here;
    // Al lado de una pared la vista no se le arrima.
    const int tileX = (int)((hero->Object.Position[0] - side * rightX) * 0.01f);
    const int tileY = (int)((hero->Object.Position[1] - side * rightY) * 0.01f);
    const float most = IsWall(tileX, tileY) ? 25.0f : 60.0f;
    side = side > most ? most : side < -most ? -most : side;
    x = side * rightX;
    y = side * rightY;
}

void DirectWalk::Confirmed(int x, int y)
{
    // Del más nuevo al más viejo.  Llegan en orden: los anteriores al que contesta ya
    // no se esperan.
    constexpr int count = (int)std::size(s_sent);
    bool found = false;
    for (int i = 0; i < count; ++i) {
        Sent& sent = s_sent[(s_newest + count - i) % count];
        if (!found && sent.waiting && sent.x == x && sent.y == y) {
            found = true;
            const DWORD took = Now() - sent.since;
            const float off = (took < 1500 ? (float)took : 1500.0f) - s_roundTrip;
            s_roundTrip += off * 0.2f;
            s_unsteady += (fabsf(off) - s_unsteady) * 0.2f;
        }
        if (found) sent.waiting = false;
    }
}

void DirectWalk::Tick(unsigned char* ent, float x, float y, bool pressed)
{
    CHARACTER* hero = AsCharacter(ent);
    const int map = (int)gMapManager.GetCurrentMap();
    if (map != s_map) {
        s_map = map;
        s_walk.active = false;
        s_walk.phase = s_walk.Stopped;
        ForgetAnswers();
        s_order = 0;
        s_orderFirst = false;
    }
    CountTiles(hero);
    s_wanted = x * x + y * y >= 0.09f;
    if (pressed || !s_wanted) s_refused = false;
    // El server lo está llevando a otra casilla (0x11): lo que se le iba a avisar
    // ya no vale, y hasta que llegue no se camina.
    if (hero->JumpTime != 0) {
        s_walk.active = false;
        s_walk.phase = s_walk.Stopped;
        ForgetAnswers();
        return;
    }
    // Congelado (SetPlayerStop en el andador) o editando.
    if (EditFlag != 0 || (ent[0x78] & 0x20)) return;

    const bool owned = OwnsPath(hero);
    if (owned || hero->Movement == 0) s_other.count = 0;
    if (!owned) {
        s_walk.active = false;
        if (hero->Movement != 0) {
            // Otro camino en curso: ese paquete ya le dijo al server dónde está.
            s_walk.phase = s_walk.Stopped;
            WatchOther(hero);
        }
    }
    const bool lost = IsLost();
    const bool orderFirst = OrderComesFirst(hero, owned, pressed);
    if (s_wanted && !orderFirst) {
        // Caminar suelta al monstruo del ataque automático.  El skill encendido
        // con un click no: espera a que el héroe pare (SkillToggle::IsWaiting).
        if (Attacking != -1 && !SkillToggle::IsActive()) {
            Attacking = -1;
            SelectedCharacter = -1;
        }
        if (!s_refused && !IsBusy(hero))
            Advance(ent, hero, owned, WalkDirection::OnScreen(x, y, FirstPerson::ControlYaw()),
                    WalkDirection::AngleOf(x, y), lost);
    } else if (owned) {
        BeginStop(hero);
    }
    // El aviso de dónde paró no llegó: va de nuevo.
    if (lost && s_sent[s_newest].waiting && (hero->Movement == 0 || s_walk.phase == s_walk.Stopped)) {
        if (hero->Movement == 0) {
            s_walk.stopX = (int)(hero->Object.Position[0] * 0.01f);
            s_walk.stopY = (int)(hero->Object.Position[1] * 0.01f);
        }
        s_walk.phase = s_walk.Stopping;
    }
    if (s_walk.phase == s_walk.Stopping && gNetwork.MoveReady()) SendStop(ent);
}
