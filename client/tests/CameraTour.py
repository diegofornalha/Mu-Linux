#!/usr/bin/env python3
"""El paseo: la cámara recorre el mapa, el héroe se queda, y al volver todo está igual.

Compila src/render/CameraTour.cpp, src/render/Camera3D.cpp, la MoveMainCamera y la cuenta
del mapa a la pantalla de producción; el mapa, el héroe, su vida, la barra de pociones y
las teclas son dobles.
"""
import argparse
from pathlib import Path
import tempfile

from CameraView import FIRST_PERSON, camera, plain
from SceneObjectPointer import build_and_run, function, read_source

SERVICES = r'''
#ifndef VK_SHIFT
#define VK_SHIFT 0x10
#endif
enum eHeroVital { VITAL_LIFE, VITAL_MANA };
struct { DWORD now[2] = { 1000, 500 }, most[2] = { 1000, 500 };
         DWORD GetCurrent(eHeroVital v) const { return now[v]; } DWORD GetMax(eHeroVital v) const { return most[v]; } } gHeroVitals;
int Attacking = -1;
bool skillOn, inLabyrinth, windowOpen, shift;
int cancelled, potionSlot = -1;
BYTE OffsetInventoryItems[64 * 0x44];
void PutPotion(int type) { potionSlot = type ? 13 : -1; const short value = (short)type; memcpy(OffsetInventoryItems + 13 * 0x44, &value, 2); }
int Item_FindQuickSlotByCategory(int category) { Require(category == 0, "mira otra poción"); return potionSlot; }
int ItemBehaviorType(int type) { return type; }
bool HUD_HasWindow() { return windowOpen; }
void PlayBuffer(int, int, int) {}
struct { void Cancel() { ++cancelled; } } gAutoWalk;
namespace SkillToggle { bool IsActive() { return skillOn; } }
namespace DirectWalk { bool IsAttack(unsigned char action) { return action == 0x26; } }
namespace LabyrinthEvent { bool Active() { return inLabyrinth; } }
namespace Platform
{
struct IInput { std::int16_t KeyState(int key) { Require(key == VK_SHIFT, "lee otra tecla"); return (std::int16_t)(shift ? 0x8000 : 0); } };
IInput& GetInput() { static IInput input; return input; }
}
'''

SCREEN = r'''
float CameraMatrix[12];
float ViewportCenterX = 320.0f, ViewportCenterY = 240.0f, PerspectiveX = 0.001f, PerspectiveY = 0.001f;
'''

MAIN = r'''
const float* const hero = s_hero.Object.Position;
float wishX, wishY;
int potions;

// Un paso, en el orden del juego: la barra de pociones (Chat_InputTick), el mando y las
// teclas (Player_ProcessInput), y la cámara.
void Step(bool q = false)
{
    if (q && !CameraTour::TakesKey()) ++potions;
    CameraTour::TickInput(wishX, wishY);
    if (q) CameraTour::Toggle();
    MoveMainCamera();
}
void Run(int steps) { while (steps--) Step(); }

float Flat(const float* a, const float* b) { return std::hypot(a[0] - b[0], a[1] - b[1]); }
float Apart(const float* a, const float* b) { return std::hypot(Flat(a, b), a[2] - b[2]); }
struct Point { float at[3]; };
Point Here() { Point p; memcpy(p.at, CameraTour::Focus(), sizeof(p.at)); return p; }

void Open(int view, float x = 12000.0f, float y = 12000.0f)
{
    SceneFlag = 4; gCamera3D.LeaveMap(); SceneFlag = 5;
    gUserSettings.view = view; gUserSettings.zoom = (int)(CameraView::Zooms[view < CameraView::First ? view : 0] * 100.0f + 0.5f);
    gCamera3D = CCamera3D();
    s_hero.Dead = 0; s_hero.Object.CurrentAction = 1;
    gHeroVitals = {};
    PutPotion(0);
    shift = false; wishX = wishY = 0.0f;
    PlaceHero(x, y, s_ground(x, y));
    CameraAngle[2] = -45.0f;
    Run(130);
}
void Begin() { Step(true); Require(CameraTour::Active(), "la Q no empieza el paseo"); }

// La Q: el paseo, o la poción de siempre.
void Key()
{
    const auto tours = [](const char* what, bool expected, int view = CameraView::Far) {
        potions = 0;
        Step(true);
        Require(CameraTour::Active() == expected && potions == !expected, what);
        if (expected) { Step(true); Require(!CameraTour::Active() && potions == 0, "otra Q no vuelve"); Run(40); }
    };
    for (const int view : { CameraView::Normal, CameraView::Near, CameraView::First }) { Open(view); tours("no era la vista de lejos", false); }
    Open(CameraView::Far); tours("de lejos no pasea", true);
    windowOpen = true; tours("con una ventana", false); windowOpen = false;
    gWindow.touch = true; tours("en el teléfono", false); gWindow.touch = false;
    inLabyrinth = true; tours("en el laberinto", false); inLabyrinth = false;
    CameraTopViewEnabled = true; tours("con la vista cenital", false); CameraTopViewEnabled = false;
    s_hero.Dead = 1; tours("muerto", false); s_hero.Dead = 0;
    tours("después de todo eso", true);

    // Con una poción en la Q: mientras haga falta, es la poción.
    for (const int type : { 448, 449, 450, 451 }) {
        PutPotion(type);
        gHeroVitals.now[VITAL_LIFE] = 1000; Run(130); tours("con la vida llena", true);
        gHeroVitals.now[VITAL_LIFE] = 890; Run(130); tours("con la vida a medio llenar", false);
    }
    PutPotion(0); tours("sin poción que tomar", true);
    PutPotion(453); tours("la de mana, con el mana lleno", true);
    gHeroVitals.now[VITAL_MANA] = 440; tours("la de mana, a medio llenar", false);
    PutPotion(456); tours("un antídoto", true);
    gHeroVitals = {}; PutPotion(449); Run(130);

    // Peleando, y hasta 5 segundos después.
    const auto calm = [&](const char* what) {
        tours(what, false); Run(110); tours(what, false); Run(130); tours("cinco segundos después", true);
    };
    s_hero.Object.CurrentAction = 0x26; Step(); s_hero.Object.CurrentAction = 1; calm("recién pegó");
    Attacking = 3; Step(); Attacking = -1; calm("recién tenía a quién pegarle");
    skillOn = true; Step(); skillOn = false; calm("recién apagó el skill");
    gHeroVitals.now[VITAL_LIFE] = 990; calm("recién le pegaron");
    gHeroVitals.now[VITAL_LIFE] = 1000; gHeroVitals.most[VITAL_LIFE] = 1100; Step();
    gHeroVitals.now[VITAL_LIFE] = gHeroVitals.most[VITAL_LIFE] = 900; Step(); tours("se sacó algo que le daba vida", true);
}

// Hacia dónde y a qué velocidad.  El héroe no se mueve.
void Moves()
{
    const struct { float x, y, turn; } keys[] = { { 0, -1, 0 }, { 1, 0, 90 }, { 0, 1, 180 }, { -1, 0, -90 }, { 1, -1, 45 }, { -1, 1, -135 } };
    for (const float yaw : { -45.0f, 0.0f, 100.0f, -170.0f })
        for (const auto& key : keys) {
            Open(CameraView::Far);
            CameraAngle[2] = yaw; Step();
            const Point stands = { { hero[0], hero[1], hero[2] } };
            cancelled = 0;
            Begin();
            Require(cancelled == 1, "el héroe sigue su camino solo");
            wishX = key.x; wishY = key.y;
            float last = 0.0f;
            for (int i = 0; i < 40; ++i) {
                const Point before = Here();
                Step();
                const Point now = Here();
                const float moved = Flat(before.at, now.at);
                Require(moved >= last - 0.01f && moved - last < 16.0f, "arranca de golpe");
                Require(i < 2 || std::fabs(Shortest(std::atan2(now.at[0] - before.at[0], now.at[1] - before.at[1]) * 57.29578f, yaw + key.turn)) < 0.5f, "va para otro lado");
                last = moved;
            }
            Require(std::fabs(last * 25.0f - 1500.0f) < 5.0f, "no va a 15 casillas por segundo");
            shift = true; Run(40);
            Point before = Here(); Step();
            Require(std::fabs(Flat(before.at, Here().at) * 25.0f - 3000.0f) < 10.0f, "con Shift no va al doble");
            shift = false; wishX = wishY = 0.0f; Run(40);
            before = Here(); Step();
            Require(Flat(before.at, Here().at) == 0.0f, "no se detiene");
            // Media palanca, media velocidad.
            wishX = key.x * (key.y != 0 ? 0.35355f : 0.5f); wishY = key.y * (key.x != 0 ? 0.35355f : 0.5f); Run(40);
            before = Here(); Step();
            Require(std::fabs(Flat(before.at, Here().at) * 25.0f - 750.0f) < 5.0f, "la palanca no regula");
            Require(std::memcmp(stands.at, hero, sizeof(stands.at)) == 0, "el héroe se movió");
        }
}

// Lo que queda en el centro es el paseo, a la distancia de siempre.
void Follows(const char* what)
{
    const Point p = Here();
    const float dx = CameraPosition[0] - p.at[0], dy = CameraPosition[1] - p.at[1], back = std::hypot(dx, dy), yaw = CameraAngle[2] * 0.017453292f;
    Require(std::fabs(dx + std::sin(yaw) * back) < 0.6f && std::fabs(dy + std::cos(yaw) * back) < 0.6f, what);
}
// Lo que se dibuja, también.
void Reaches()
{
    const Point p = Here();
    Require(farGround == p.at[2] - 150.0f && DrawDistance::x == p.at[0] && DrawDistance::y == p.at[1], "dibuja lo de alrededor del héroe");
}

float Relief(float x, float y) { return 191.0f + 190.0f * std::sin(x * 0.0031f) * std::cos(y * 0.0027f); }
float Cliffs(float x, float y) { const int step = ((int)(x / 700.0f) + (int)(y / 900.0f)) % 3; return step * 130.0f; }

// Va por encima de lomas y barrancos, a cualquier distancia e inclinación, sin sacudirse, y
// no sale del mapa.
int Ground()
{
    int steps = 0;
    for (auto ground : { FlatGround, Relief, Cliffs }) {
        s_ground = ground;
        for (const float yaw : { -45.0f, 45.0f, 135.0f, -135.0f, 0.0f, 90.0f }) for (const int notch : { 0, 14 }) for (const float tilt : { 0.0f, -40.0f, 40.0f }) {
            Open(CameraView::Far, 700.0f, 700.0f);
            Begin();
            CameraAngle[2] = yaw;
            gCamera3D.WheelView(notch);
            Run(60);
            gCamera3D.TurnByMouse({ 0.0f, tilt });
            Run(60);
            wishY = -1.0f; shift = steps % 2 != 0;
            for (int i = 0; i < 400; ++i, ++steps) {
                if (i % 100 == 99) CameraAngle[2] = Shortest(0.0f, CameraAngle[2] + 70.0f);
                const Point before = Here();
                const float camera = CameraPosition[2];
                Step();
                const Point now = Here();
                Require(Flat(before.at, now.at) < 121.0f && std::fabs(now.at[2] - before.at[2]) < 45.0f, "se sacude");
                Require(i % 100 == 99 || std::fabs(CameraPosition[2] - camera) < 90.0f, "la cámara salta");
                for (int axis = 0; axis < 2; ++axis) Require(now.at[axis] >= 700.0f && now.at[axis] <= 24800.0f, "se va del mapa");
                Require(i % 100 == 99 || CameraPosition[2] > ground(std::fmin(std::fmax(CameraPosition[0], 0.0f), 25500.0f), std::fmin(std::fmax(CameraPosition[1], 0.0f), 25500.0f)) + 100.0f, "queda contra el suelo");
                Follows("el centro no es el paseo");
                Reaches();
            }
        }
    }
    s_ground = FlatGround;
    // En el aire, como en Icarus: a la misma altura sobre el suelo.
    Open(CameraView::Far); PlaceHero(12000.0f, 12000.0f, 300.0f); Run(2); Begin(); wishX = 1.0f; Run(100);
    Require(std::fabs(Here().at[2] - 300.0f) < 0.01f, "baja al suelo");
    return steps;
}

// Girada, inclinada y acercada: nada de eso se guarda, y al volver está como antes.
int Returns()
{
    int most = 0;
    for (int round = 0; round < 400; ++round) {
        s_ground = round % 3 ? FlatGround : Relief;
        Open(CameraView::Far, 5000.0f + Random(15000), 5000.0f + Random(15000));
        gUserSettings.zoom = 145;
        if (round % 4 == 1) { gCamera3D.TurnByMouse({ (float)(Random(360) - 180), (float)(Random(60) - 35) }); Run(60); }
        if (round % 4 == 2) { gCamera3D.WheelView(Random(3) - 1); Run(60); }
        Step();
        const Pose outside = Now3D();
        saves = 0;
        Begin();
        const bool away = round % 2 != 0;
        const Point start = Here();
        // Lejos: hacia el centro del mapa, así hay lugar.
        if (away) CameraAngle[2] = std::atan2(12800.0f - hero[0], 12800.0f - hero[1]) * 57.29578f;
        for (int i = 0; i < (away ? 90 : 25); ++i) {
            wishX = away ? 0.0f : (float)(Random(3) - 1); wishY = away ? -1.0f : (float)(Random(3) - 1);
            gCamera3D.TurnByMouse(away ? CCamera3D::Turn{ 0.0f, 0.3f } : CCamera3D::Turn{ (float)(Random(21) - 10), (float)(Random(11) - 5) });
            if (away ? i == 80 : i % 5 == 0) gCamera3D.WheelView(away ? 5 : Random(5) - 2);
            Step();
        }
        Require(gCamera3D.GetView() == CameraView::Far && saves == 0, "el paseo cambia o guarda la vista");
        const float apart = Flat(Here().at, start.at);
        Require(away ? apart > 3000.0f : apart < 3000.0f, "la prueba no llegó adonde iba");
        wishX = wishY = 0.0f;
        gCamera3D.TurnByMouse({ 7.0f, 3.0f });     // el mouse se sigue moviendo al apretar la Q
        // El héroe camina mientras la cámara vuelve.
        const bool walks = round % 8 > 5;
        Point before = Here();
        Step(true);
        Require(!CameraTour::Active(), "no termina");
        float left = Flat(Here().at, hero);
        Require(CameraTour::Showing() == !away && (!away || left == 0.0f), "de lejos se desliza, o de cerca corta");
        int steps = 1;
        for (; CameraTour::Showing(); ++steps) {
            const Point now = Here();
            Require(Apart(before.at, now.at) < 330.0f && steps < 20, "vuelve a los saltos");
            before = now;
            if (walks) PlaceHero(hero[0] + 12.0f, hero[1], s_ground(hero[0] + 12.0f, hero[1]));
            Step();
            Require(Flat(Here().at, hero) <= left + 12.01f, "se aleja");
            left = Flat(Here().at, hero);
        }
        Require(Apart(before.at, hero) < 16.0f || away, "el último tramo salta");
        if (away) {
            Require(Bits(CameraAngle[2]) == Bits(outside.angle[2]), "de golpe, queda girada");
            Step();
        }
        Require(Bits(gCamera3D.ControlYaw()) == Bits(outside.angle[2]), "la W no va hacia donde va a quedar mirando");
        for (; !walks && !Same(outside, Now3D()); ++steps) { Require(steps < 90, "la cámara no queda como estaba"); Step(); }
        Run(90);
        Pose now = Now3D();
        if (walks) for (int axis = 0; axis < 3; ++axis) { Require(std::fabs(now.position[axis] - hero[axis] - (outside.position[axis] - start.at[axis])) < 0.02f || round % 3 == 0, "no quedó con el héroe"); now.position[axis] = outside.position[axis]; }
        Require(round % 3 == 0 || (Same(outside, now) && saves == 0), "la cámara no queda como estaba");
        most = steps > most ? steps : most;
    }
    s_ground = FlatGround;
    // Dos veces seguidas: sigue desde donde iba, y vuelve a la de antes de la primera.
    Open(CameraView::Far);
    const Pose outside = Now3D();
    Begin(); wishX = 1.0f; gCamera3D.TurnByMouse({ 80.0f, 0.0f }); Run(40); wishX = 0.0f;
    Step(true); Run(4);
    const Point middle = Here();
    Require(Flat(middle.at, hero) > 100.0f, "la prueba volvió antes");
    Begin();
    Require(Flat(middle.at, Here().at) < 300.0f && Flat(Here().at, hero) > 100.0f, "al volver a empezar salta");
    Run(5); Step(true); Run(90);
    Require(Same(outside, Now3D()), "dos paseos seguidos la dejan girada");
    return most;
}

// Lo que lo termina.
void Ends()
{
    const auto far = [] { Open(CameraView::Far); Begin(); wishX = 1.0f; Run(90); wishX = 0.0f; DAT_07e11d9c = 0; };
    const auto follows = [](const char* what) { Require(!CameraTour::Showing() && Flat(CameraTour::Focus(), hero) == 0.0f, what); };
    far(); gHeroVitals.now[VITAL_LIFE] = 910; Step(); Require(CameraTour::Active() && DAT_07e11d9c == 0, "un rasguño lo termina");
    gHeroVitals.now[VITAL_LIFE] = 890; Step(); follows("lo atacan y sigue"); Require(DAT_07e11d9c == 1 && std::strcmp(Notice, "atacado") == 0, "no avisa");
    potions = 0; PutPotion(449); Step(true); Require(potions == 1 && !CameraTour::Active(), "recién atacado, la Q no es la poción");
    // Se cuenta desde lo que se fue curando.
    far(); gHeroVitals.now[VITAL_LIFE] = 910; Step(); gHeroVitals.now[VITAL_LIFE] = 1000; Step(); gHeroVitals.now[VITAL_LIFE] = 905; Step();
    Require(CameraTour::Active(), "cuenta lo que ya se curó");
    gHeroVitals.now[VITAL_LIFE] = gHeroVitals.most[VITAL_LIFE] = 500; Step(); Require(CameraTour::Active(), "cambiar de equipo lo termina");
    far(); s_hero.Dead = 1; Step(); follows("muerto y sigue");
    far(); gMapManager.map = 3; PlaceHero(3000.0f, 4000.0f, 0.0f); Step(); follows("otro mapa y sigue"); gMapManager.map = 0;
    // De cerca también es de golpe: el héroe ya no está donde estaba.
    Open(CameraView::Far); Begin(); PlaceHero(12000.0f, 13000.0f, 0.0f); Step(); follows("se teletransporta y sigue");

    // Otra vista: la normal con su ángulo, y las demás con el de antes.
    far(); gCamera3D.TurnByMouse({ 70.0f, -10.0f }); Step(); gCamera3D.NextView(); Run(90);
    Require(!CameraTour::Active() && gCamera3D.GetView() == CameraView::Normal && Bits(CameraAngle[2]) == Bits(-45.0f) && CameraPosition[2] == hero[2] + 850.0f, "la Z");
    far(); gCamera3D.Restore(); Run(90);
    Require(!CameraTour::Active() && gCamera3D.GetView() == CameraView::Normal && Bits(CameraAngle[2]) == Bits(-45.0f), "F11");
    Open(CameraView::Far); gCamera3D.TurnByMouse({ 30.0f, 0.0f }); Run(2); Begin(); gCamera3D.TurnByMouse({ 70.0f, -10.0f }); Run(9);
    gCamera3D.SetView(CameraView::Near); Run(90);
    Require(!CameraTour::Showing() && gCamera3D.GetView() == CameraView::Near && std::fabs(CameraAngle[2] + 15.0f) < 0.001f, "elegir otra vista");
    Require(gUserSettings.view == CameraView::Near && gUserSettings.zoom == 55, "no guarda la vista elegida");
    far(); gCamera3D.SetView(CameraView::First); Run(2); follows("la primera persona"); Require(gCamera3D.GetView() == CameraView::First, "no entra en primera persona");

    // Salir del mapa.
    far(); gCamera3D.WheelView(9); Run(60);
    SceneFlag = 4; gCamera3D.LeaveMap(); SceneFlag = 5;
    follows("fuera del mapa sigue"); CameraAngle[2] = -45.0f; Run(3);
    Require(gCamera3D.GetView() == CameraView::Far && std::fabs(CameraPosition[2] - hero[2] - 850.0f - CameraView::At(1.45f).up) < 0.01f, "al volver a entrar quedó cerca");
}

// Doble click en el mapa del Tab.
void Jumps()
{
    Open(CameraView::Far);
    CameraTour::GoTo(200, 40); Step();
    Require(!CameraTour::Active() && Flat(CameraTour::Focus(), hero) == 0.0f, "sin paseo mueve la cámara");
    s_ground = Relief;
    Open(CameraView::Far); Begin(); wishX = 1.0f; Run(20); wishX = 0.0f;
    CameraTour::GoTo(200, 40);
    Require(Here().at[0] == 20050.0f && Here().at[1] == 4050.0f, "va a otra casilla");
    Step(); Follows("la cámara no llegó");
    Require(std::fabs(Here().at[0] - 20050.0f) < 1.0f && std::fabs(Here().at[1] - 4050.0f) < 1.0f, "sigue de largo");
    CameraTour::GoTo(0, 255); Require(Here().at[0] == 800.0f && Here().at[1] == 24800.0f, "sale del mapa");
    s_ground = FlatGround;
}

// Los cuadros entre paso y paso: parejos, girando o no, y el último es el del paso.
void Frames()
{
    Open(CameraView::Far); Begin();
    wishY = -1.0f; Run(40);
    for (int i = 0; i < 60; ++i) {
        const Pose last = Now3D();
        const Point from = Here();
        const bool turns = i % 2 != 0;
        if (turns) gCamera3D.TurnByKeys({ 4.8f, 0.0f });
        Step();
        const Pose step = Now3D();
        const Point to = Here();
        float before[3];
        memcpy(before, last.position, sizeof(before));
        for (const float alpha : { 0.25f, 0.5f, 0.75f, 1.0f }) {
            // Lo que hace RenderInterpolation_Begin.
            for (int axis = 0; axis < 3; ++axis) CameraPosition[axis] = last.position[axis] + (step.position[axis] - last.position[axis]) * alpha;
            CameraAngle[2] = last.angle[2] + Shortest(last.angle[2], step.angle[2]) * alpha;
            s_alpha = alpha;
            gCamera3D.ApplyTurn();
            for (int axis = 0; axis < 3; ++axis)
                Require(std::fabs(CameraTour::Focus()[axis] - from.at[axis] - (to.at[axis] - from.at[axis]) * alpha) < 0.01f, "el centro no va parejo");
            Follows("al dibujar mira a otro lado");
            Require(Apart(before, CameraPosition) < (turns ? 62.0f : 16.0f), "un cuadro salta");
            memcpy(before, CameraPosition, sizeof(before));
        }
        s_alpha = 1.0f;
        for (int axis = 0; axis < 3; ++axis) Require(std::fabs(CameraPosition[axis] - step.position[axis]) < 0.02f, "el último cuadro no es el del paso");
        Put(step);
    }
}

// El clima, los bichos y el oído van con la cámara, y el héroe sigue en su lugar.
void Around()
{
    Open(CameraView::Far);
    const Point stands = { { hero[0], hero[1], hero[2] } };
    { CameraTour::Surroundings around; Require(std::memcmp(stands.at, hero, 12) == 0, "sin paseo mueve al héroe"); }
    Begin(); wishX = 1.0f; Run(50);
    const Point tour = Here();
    { CameraTour::Surroundings around; Require(std::memcmp(tour.at, hero, 12) == 0, "no rodean a la cámara"); }
    Require(std::memcmp(stands.at, hero, 12) == 0 && Flat(tour.at, hero) > 1000.0f, "el héroe no vuelve a su lugar");
}

// De lejos, los que quedaron con el héroe se pierden en la niebla: su nombre y su barra de
// vida no quedan flotando.
void Names()
{
    // Los ojos en el origen y mirando hacia -z, como la cámara del dibujo.
    CameraMatrix[0] = CameraMatrix[5] = CameraMatrix[10] = 1.0f;
    const auto shown = [](float ahead) { float at[3] = { 0.0f, 0.0f, -ahead }; int x, y; Camera_ProjectWorldToScreen(at, &x, &y); return x == 160 && y == 120; };
    Open(CameraView::Far);
    Require(shown(100.0f) && shown(CameraViewFar - 1.0f) && !shown(CameraViewFar + 1.0f) && !shown(-100.0f), "lo que no se dibuja tiene nombre");
    SceneFlag = 4; Require(shown(90000.0f) && !shown(-100.0f), "faltan nombres al elegir personaje"); SceneFlag = 5;
    float last = CameraViewFar;
    for (int i = 0; i < 80; ++i) {
        gCamera3D.TurnByMouse({ 0.0f, -0.5f });
        Step();
        const float fog = CameraViewFar * (1.0f - 0.15f * gCamera3D.HorizonWeight());
        Require(shown(fog - 1.0f) && !shown(fog + 1.0f) && std::fabs(fog - last) < 150.0f, "la niebla no tapa los nombres");
        last = fog;
    }
    Require(gCamera3D.HorizonWeight() == 1.0f && last == Camera_FogEnd() && last < CameraViewFar, "la prueba no llegó al horizonte");
}

int main()
{
    Key();
    Moves();
    const int ground = Ground();
    const int back = Returns();
    Ends();
    Jumps();
    Frames();
    Around();
    Names();
    std::printf("CameraTour: la Q y la poción, %d pasos sobre lomas y barrancos, 400 vueltas (%d ms como mucho), lo que lo termina, "
                "el mapa, los cuadros, lo que lo rodea y los nombres en la niebla OK\n", ground, back * 40);
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    args = parser.parse_args()
    projection = read_source("src/render/Camera.cpp")
    source = (camera(FIRST_PERSON, SERVICES + plain("src/render/CameraTour.h"))
              + plain("src/render/CameraTour.cpp") + SCREEN
              + function(read_source("src/game/math/Math_3D.cpp"), "Vector_Transform")
              + "".join(function(projection, name) + "\n" for name in ("Camera_FogWeight", "Camera_FogEnd", "Camera_ProjectWorldToScreen"))
              + MAIN)
    with tempfile.TemporaryDirectory(prefix="mu-camera-tour-") as temp:
        print(build_and_run(Path(temp) / "current", source, args), end="")


if __name__ == "__main__":
    main()
