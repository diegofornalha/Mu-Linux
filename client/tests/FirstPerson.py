#!/usr/bin/env python3
"""Primera persona: la cámara entra y sale de los ojos sin tocar la de siempre.

Compila src/render/FirstPerson.cpp, src/render/Camera3D.cpp y la MoveMainCamera de
producción; el mapa, el héroe, el mouse, el reloj y el paseo son dobles.  También el mouse
y las flechas girando la cámara de afuera, que salen de acá.
"""
import argparse
from pathlib import Path
import re
import tempfile

from CameraView import camera, plain
from SceneObjectPointer import build_and_run, function, read_source

# El corte del rayo del mouse con la caja de cada personaje.
BOXES = ("Math_Fmin", "Math_Fmax", "Vec3_Cross", "Collision_ObbAxisOverlap", "Collision_SegmentToOBB")

SERVICES = r'''
char MouseOnWindow = 0;
DWORD MouseX = 0, MouseY = 0;
namespace DirectWalk { void Drift(float& x, float& y) { x = y = 0.0f; } }
int GetScreenWidth() { return 640; }
bool PadControls_CursorAway(int&, int&) { return false; }
#ifndef VK_LEFT
enum { VK_LEFT = 0x25, VK_UP, VK_RIGHT, VK_DOWN };
#endif
namespace Platform
{
struct IInput
{
    bool locked = false, refuses = false, wanted = false;
    int asked = 0, held = 0, tapped = 0;   // las teclas
    float x = 0, y = 0;
    void SetMouseLook(bool on) { wanted = on; if (on) { ++asked; locked = !refuses; } else locked = false; x = y = 0; }
    bool HasMouseLook() { return locked; }
    bool TakeMouseLook(float& outX, float& outY) { outX = x; outY = y; x = y = 0; return outX != 0 || outY != 0; }
    void LookStick(bool, float& outX, float& outY) { outX = outY = 0; }
    std::int16_t KeyState(int key)
    {
        const std::int16_t state = (std::int16_t)((key == held ? 0x8000 : 0) | (key == tapped ? 1 : 0));
        if (key == tapped) tapped = 0;
        return state;
    }
};
IInput& GetInput() { static IInput input; return input; }
struct ITimer { DWORD now = 1000; DWORD Ticks() { return now; } };
ITimer& GetTimer() { static ITimer timer; return timer; }
}
'''

MAIN = r'''
Platform::IInput& input = Platform::GetInput();
void Step(bool uiOpen = false, bool keysBlocked = false)
{
    Platform::GetTimer().now += 40;
    FirstPerson::TickInput(uiOpen, keysBlocked);
    MoveMainCamera();
}
void Run(int steps) { while (steps--) Step(); }

// Sin elegirla no cambia nada; entrar y salir desde cualquier vista, girada o no, vuelve
// a la misma cámara, bit por bit, y ningún paso es un salto (más de 400 no se interpola).
int EnterAndLeave()
{
    int rounds = 0;
    for (int round = 0; round < 300; ++round, ++rounds) {
        const int view = round % 3;
        const float facing = 45.0f * Random(8);
        PlaceHero(5000.0f + Random(9000), 5000.0f + Random(9000), 100.0f + Random(300), facing);
        s_hero.Helper.Type = round % 5 == 4 ? 818 : 0;
        gCamera3D.SetView(view);
        Run(80);
        if (view != CameraView::Normal && round % 2) {
            for (const int key : { VK_LEFT, VK_DOWN, VK_RIGHT, VK_UP }) { input.held = key; Run(Random(30)); }
            input.held = 0;
            Run(2);
        }
        Require(!FirstPerson::Showing() && FirstPerson::Weight() == 0.0f && !FirstPerson::Aiming(), "se metió sola");
        const Pose outside = Now3D();
        Step();
        Require(Same(outside, Now3D()), "la de siempre se mueve sola");

        gCamera3D.SetView(CameraView::First);
        Pose last = Now3D();
        float weight = 0.0f;
        int steps = 0;
        while (FirstPerson::Weight() < 1.0f) {
            Step();
            const Pose p = Now3D();
            float moved = 0.0f;
            for (int axis = 0; axis < 3; ++axis) moved += (p.position[axis] - last.position[axis]) * (p.position[axis] - last.position[axis]);
            Require(moved < 390.0f * 390.0f, "un paso demasiado largo");
            Require(std::fabs(Shortest(last.angle[2], p.angle[2])) < 40.0f, "gira por el lado largo");
            Require(FirstPerson::Weight() > weight, "no avanza");
            weight = FirstPerson::Weight();
            last = p;
            Require(++steps <= FirstPersonLook::Steps, "no llega");
        }
        Require(steps == FirstPersonLook::Steps && FirstPerson::Inside(), "llega antes o después");
        const float eye = s_hero.Helper.Type ? 200.0f : 150.0f;
        Require(std::fabs(CameraPosition[0] - s_hero.Object.Position[0]) < 0.01f && std::fabs(CameraPosition[1] - s_hero.Object.Position[1]) < 0.01f
             && std::fabs(CameraPosition[2] - s_hero.Object.Position[2] - eye) < 0.01f, "no está en los ojos");
        Require(CameraFOV == 60.0f && CameraViewFar == CameraView::HorizonRange(0.0f) * 1.5f && DrawDistance::range > 3000.0f, "lente o alcance");
        // Mira hacia donde miraba el héroe, y caminar "hacia arriba" va para ahí.
        const WalkDirection::Step ahead = WalkDirection::Neighbor(facing);
        float forward[3];
        Forward(forward);
        const float length = std::sqrt((float)(ahead.x * ahead.x + ahead.y * ahead.y));
        Require((forward[0] * ahead.x + forward[1] * ahead.y) / length > 0.98f, "mira hacia otro lado");
        Require(WalkDirection::Neighbor(WalkDirection::OnScreen(0.0f, -1.0f, FirstPerson::ControlYaw())) == ahead, "la W va hacia otro lado");
        // Adentro, el mouse y las flechas giran la vista y no la cámara de afuera.
        for (int i = 0; i < 5; ++i) {
            input.x = (float)(Random(400) - 200); input.y = (float)(Random(200) - 100);
            input.held = i % 2 ? VK_LEFT : VK_DOWN;
            Step();
        }
        input.held = 0;

        gCamera3D.SetView(view);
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
    gCamera3D.SetView(CameraView::First);
    Run(FirstPersonLook::Steps + 1);
    Require(FirstPerson::Weight() == 1.0f, "no entró");
}
void Leave(int view = CameraView::Near)
{
    gCamera3D.SetView(view);
    Run(FirstPersonLook::Steps + 2);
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
    Require(std::fabs(Shortest(drawn, CameraAngle[2])) < 0.001f, "el paso no sigue a lo dibujado");
    // 0,04 grados por punto y velocidad, con la pantalla de 480.
    Require(std::fabs(Shortest(step.angle[2], drawn) - 100.0f * 0.2f * 0.5f) < 0.001f, "cuánto gira");
    // Arriba y abajo tienen tope.
    input.y = 10000.0f; Step(); Forward(after);
    Require(after[2] < -0.9f && after[2] > -0.999f, "tope de abajo");
    input.y = -20000.0f; Step(); Forward(after);
    Require(after[2] > 0.8f && after[2] < 0.95f, "tope de arriba");
    // Las flechas: 120 grados por segundo, parejos entre paso y paso.
    const float start = CameraAngle[2];
    input.held = VK_RIGHT;
    float turned = 0.0f, lastYaw = start;
    for (int i = 0; i < 25; ++i) {
        Step();
        const Pose pose = Now3D();
        for (float alpha : { 0.25f, 0.5f, 0.75f, 1.0f }) {
            s_alpha = alpha;
            FirstPerson::ApplyLook();
            const float moved = Shortest(lastYaw, CameraAngle[2]);
            Require(std::fabs(moved - 1.2f) < 0.01f, "el giro de las flechas salta");
            turned += moved;
            lastYaw = CameraAngle[2];
        }
        s_alpha = 1.0f;
        memcpy(CameraAngle, pose.angle, sizeof(CameraAngle));
    }
    Require(std::fabs(turned - 120.0f) < 0.1f, "las flechas no giran 120 grados por segundo");
    // Arriba mira hacia arriba, y abajo hacia abajo.
    input.held = VK_DOWN; Forward(before); Run(5); Forward(after);
    Require(after[2] < before[2] - 0.05f, "la flecha de abajo no mira hacia abajo");
    input.held = VK_UP; Forward(before); Run(5); Forward(after);
    Require(after[2] > before[2] + 0.05f, "la flecha de arriba no mira hacia arriba");
    input.held = 0;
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
    Leave();
    input.held = VK_RIGHT; Run(20); input.held = 0;
    Enter();
    gCamera3D.Restore();
    Run(40);
    Require(!FirstPerson::Showing() && Bits(CameraAngle[2]) == Bits(-45.0f), "F11 no repuso el giro");
    // Salir del mapa y volver a entrar.
    Enter();
    SceneFlag = 4; FirstPerson::TickInput(true, true);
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

// Las flechas y el mouse con la cámara de afuera.
void Outside()
{
    PlaceHero(9000.0f, 9000.0f, 170.0f);
    for (const int view : { CameraView::Normal, CameraView::Near, CameraView::Far }) {
        gCamera3D.SetView(CameraView::Normal); Run(80);             // derecha
        gCamera3D.SetView(view); Run(80);
        const Pose start = Now3D();
        // Una ventana abierta no las frena; el chat, sí, y con la interfaz táctil no hay.
        input.held = VK_RIGHT;
        Step(false, true); Step(true, true);
        gWindow.touch = true; Step(); gWindow.touch = false;
        Require(Same(start, Now3D()), "gira escribiendo en el chat, o en el teléfono");
        for (int i = 0; i < 25; ++i) Step(i % 2 != 0);
        Require(std::fabs(Shortest(start.angle[2], CameraAngle[2]) - 120.0f) < 0.05f, "las flechas no giran 120 grados por segundo");
        Require(Bits(FirstPerson::ControlYaw()) == Bits(CameraAngle[2]), "la W no sigue a la cámara");
        input.held = 0; Step();
        const Pose turned = Now3D();
        Run(10);
        Require(Same(turned, Now3D()), "sigue girando sola");
        input.tapped = VK_UP; Step(); Require(CameraAngle[0] < turned.angle[0], "un toque corto se pierde"); Step();
        input.held = VK_UP; Run(30);
        Require(CameraAngle[0] < turned.angle[0] - 20.0f && CameraPosition[2] < turned.position[2] - 150.0f, "la flecha de arriba no mira hacia arriba");
        input.held = VK_DOWN; Run(60);
        Require(CameraAngle[0] > turned.angle[0] + 20.0f && CameraPosition[2] > turned.position[2] + 200.0f, "la flecha de abajo no mira hacia abajo");
        input.held = 0;
        Require(!input.wanted && !FirstPerson::Aiming(), "las flechas toman el mouse");
    }

    // La X: el mouse gira, con el cursor en la mira.
    gCamera3D.SetView(CameraView::Normal); Run(80);
    MouseX = 77; MouseY = 55;
    int x, y;
    gCamera3D.ToggleMouse(); Run(2);
    FirstPerson::Crosshair(x, y);
    Require(FirstPerson::Aiming() && x == 320 && y == 140 && MouseX == 320 && MouseY == 140, "la mira de afuera");
    Require(!FirstPerson::TakesClick() && !FirstPerson::WaitsClick(), "se come un golpe");
    const Pose step = Now3D();
    input.x = 100.0f;
    FirstPerson::ApplyLook();
    const float drawn = CameraAngle[2];
    Require(std::fabs(Shortest(step.angle[2], drawn) - 10.0f) < 0.001f, "el mouse no se ve en el cuadro");
    Put(step);                                                      // Simulation_EndRender
    Step();
    Require(std::fabs(Shortest(drawn, CameraAngle[2])) < 0.001f, "el paso no sigue a lo dibujado");
    input.x = 100.0f; Step();
    Require(std::fabs(Shortest(drawn, CameraAngle[2]) - 10.0f) < 0.001f, "lo que se movió antes del paso se pierde");
    // Una ventana lo suelta y al cerrarla sigue; Esc la apaga, y el cursor es el de siempre.
    Step(true);
    Require(!FirstPerson::Aiming() && !input.locked && MouseX == 77 && MouseY == 55, "la ventana no soltó el cursor");
    MouseX = 100; Run(2);
    Require(FirstPerson::Aiming() && MouseX == 320, "al cerrar la ventana no sigue");
    input.locked = false; Run(3);
    Require(!FirstPerson::Aiming() && !gCamera3D.MouseTurns() && !input.wanted && MouseX == 100 && MouseY == 55, "Esc no la apaga");
    Require(!FirstPerson::TakesClick() && !FirstPerson::WaitsClick(), "sin girar se come un click");
    // Un navegador que se niega.
    input.refuses = true; gCamera3D.ToggleMouse(); Run(60);
    Require(!gCamera3D.MouseTurns() && !input.wanted, "insiste para siempre");
    input.refuses = false;
    // La X otra vez la apaga.
    gCamera3D.ToggleMouse(); Run(2); gCamera3D.ToggleMouse(); Run(2);
    Require(!FirstPerson::Aiming() && !input.wanted, "la X no la apaga");

    // Con la primera persona en el medio no se suelta, y adentro la X suelta y vuelve a tomar.
    gCamera3D.ToggleMouse(); Run(2);
    const int asked = input.asked;
    Enter();
    FirstPerson::Crosshair(x, y);
    Require(FirstPerson::Aiming() && y == 240 && MouseY == 240 && input.asked == asked, "al entrar lo suelta");
    Leave(CameraView::Far);
    Require(FirstPerson::Aiming() && gCamera3D.MouseTurns() && MouseY == 140 && input.asked == asked, "al salir lo suelta");
    Enter();
    gCamera3D.ToggleMouse(); Run(2);
    Require(!FirstPerson::Aiming() && FirstPerson::WaitsClick() && MouseX == 100, "la X no suelta el cursor");
    gCamera3D.ToggleMouse(); Run(2);
    Require(FirstPerson::Aiming() && !FirstPerson::WaitsClick(), "la X no vuelve a mirar");
    gCamera3D.ToggleMouse(); Run(2);
    Leave();
    Require(!FirstPerson::Aiming() && !input.wanted && !gCamera3D.MouseTurns(), "la soltó y al salir la toma");
    gCamera3D.ToggleMouse(); Run(2);
    SceneFlag = 4; FirstPerson::TickInput(true, true);
    Require(!input.locked && !gCamera3D.MouseTurns(), "fuera del mapa sigue tomado");
    SceneFlag = 5; CameraAngle[2] = -45.0f;
    Run(2);
    Require(!input.wanted, "al volver a entrar lo toma solo");
}

// De paseo (CameraTour.h) el mouse gira la cámara de afuera, pero suelto espera un click,
// como en primera persona.
void Tour()
{
    PlaceHero(9000.0f, 9000.0f, 170.0f);
    gCamera3D.SetView(CameraView::Far); Run(80);
    MouseX = 77; MouseY = 55;
    touring = true; Run(2);
    Require(FirstPerson::Aiming() && !FirstPerson::TakesClick() && !FirstPerson::WaitsClick(), "el paseo no toma el mouse");
    const float yaw = CameraAngle[2];
    input.x = 100.0f; Step();
    Require(std::fabs(Shortest(yaw, CameraAngle[2]) - 10.0f) < 0.001f, "el mouse no gira el paseo");
    Step(true);
    Require(!FirstPerson::Aiming() && MouseX == 77 && MouseY == 55 && !FirstPerson::WaitsClick() && !FirstPerson::TakesClick(), "la ventana no soltó el cursor");
    Run(2); Require(FirstPerson::Aiming(), "al cerrar la ventana no sigue");
    // Esc, y la X: un click o la X lo vuelven a tomar, y el paseo sigue.
    input.locked = false; Run(50);
    Require(!FirstPerson::Aiming() && FirstPerson::WaitsClick() && gCamera3D.MouseTurns() && MouseX == 77, "Esc no lo suelta");
    Require(FirstPerson::TakesClick(), "el click no lo vuelve a tomar");
    Step(); Require(FirstPerson::Aiming(), "no volvió a girar con el click");
    gCamera3D.ToggleMouse(); Run(50); Require(!FirstPerson::Aiming() && FirstPerson::WaitsClick(), "la X no suelta el cursor");
    gCamera3D.ToggleMouse(); Run(2); Require(FirstPerson::Aiming(), "la X no lo vuelve a tomar");
    // Al terminar queda como antes de empezar: suelto, o con la X.
    touring = false; Run(2);
    Require(!FirstPerson::Aiming() && !input.wanted && MouseX == 77 && !FirstPerson::WaitsClick(), "el paseo se queda con el mouse");
    gCamera3D.ToggleMouse(); Run(2); touring = true; Run(2); touring = false; Run(2);
    Require(FirstPerson::Aiming() && gCamera3D.MouseTurns(), "el paseo apaga la X");
    gCamera3D.ToggleMouse(); Run(2);
    Require(!FirstPerson::Aiming(), "la X no la apaga");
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

// Por los ojos, el click le pega al jugador que está en la mira: de cerca, mirando derecho,
// la caja del juego (Entity_Spawn.cpp) le queda por debajo.  De afuera es la del juego.
void Rivals()
{
    PlaceHero(8000.0f, 8000.0f, 165.0f);
    CHARACTER rival{};
    float ahead[3], box[12];
    auto place = [&](float tiles) {
        const float side = std::sqrt(ahead[0] * ahead[0] + ahead[1] * ahead[1]);
        const float made[12] = { 8000.0f + ahead[0] / side * tiles * 100.0f - 60.0f, 8000.0f + ahead[1] / side * tiles * 100.0f - 60.0f, 165.0f,
                                 100, 0, 0, 0, 100, 0, 0, 0, 120 };
        memcpy(box, made, sizeof(box));
    };
    auto hit = [&] {
        float far[3];
        for (int axis = 0; axis < 3; ++axis) far[axis] = CameraPosition[axis] + ahead[axis] * 5000.0f;
        return Collision_SegmentToOBB(CameraPosition, far, box);
    };
    Forward(ahead); place(1);
    FirstPerson::RaiseBox(&rival, box);
    Require(box[11] == 120.0f, "de afuera la caja no es la del juego");

    gCamera3D.SetView(CameraView::First);
    Run(FirstPersonLook::Steps + 1);
    Forward(ahead); place(1);
    Require(!hit(), "la caja del juego ya alcanzaba de cerca: RaiseBox sobra");
    // Como empieza la vista (8 grados hacia abajo) y derecho al frente, a pie y montado.
    for (const float turn : { 0.0f, -8.0f }) {
        input.y = turn * 10.0f;
        Run(2);
        Require(std::fabs(CameraAngle[0] + 82.0f - turn) < 0.01f, "no mira adonde se quería probar");
        Forward(ahead);
        for (const short helper : { 0, 818 })
            for (float tiles = 1.0f; tiles <= 7.0f; tiles += 0.5f) {
                rival.Helper.Type = helper;
                place(tiles);
                FirstPerson::RaiseBox(&rival, box);
                Require(hit(), "el click le pasa por encima al que está en la mira");
            }
    }
    // Por encima de la cabeza no hay nadie.
    input.y = -300.0f;
    Run(2);
    Forward(ahead);
    rival.Helper.Type = 0;
    place(1);
    FirstPerson::RaiseBox(&rival, box);
    Require(!hit(), "la caja sigue por encima de la cabeza");
    gCamera3D.SetView(CameraView::Near);
    Run(FirstPersonLook::Steps + 2);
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
    Outside();
    Tour();
    Targets();
    Rivals();
    Effects();
    Glows();
    std::printf("FirstPerson: %d entradas y salidas con la cámara de siempre intacta, vista, mouse, cámara de afuera, objetivos y efectos OK\n", rounds);
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    args = parser.parse_args()

    boxes = re.sub(r"\bdouble\s+(?=__cdecl Math_)", "float ", read_source("src/scenes/Scene_CharSelect_Nav.cpp"))
    source = (camera(SERVICES + plain("src/game/core/WalkDirection.h") + plain("src/render/FirstPerson.h"))
              + plain("src/render/FirstPerson.cpp") + "\n".join(function(boxes, name) for name in BOXES) + MAIN)
    with tempfile.TemporaryDirectory(prefix="mu-first-person-") as temp:
        print(build_and_run(Path(temp) / "current", source, args), end="")


if __name__ == "__main__":
    main()
