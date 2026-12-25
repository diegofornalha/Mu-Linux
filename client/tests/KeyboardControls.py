#!/usr/bin/env python3
"""Teclado: WASD camina o lleva el paseo, y con la X los botones del mouse pelean.

Compila src/game/core/KeyboardControls.cpp de producción, con la tabla de opciones de
verdad; las teclas, lo guardado, la cámara y el chat son dobles.
"""
import argparse
from pathlib import Path
import tempfile

from CameraView import plain
from SceneObjectPointer import build_and_run

SERVICES = r'''
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <set>
#include <string>
#include <vector>
void Require(bool ok, const char* what) { if (!ok) { std::printf("FALLA: %s\n", what); std::exit(1); } }
enum { VK_SHIFT = 0x10, VK_CONTROL = 0x11, VK_LEFT = 0x25, VK_UP, VK_RIGHT, VK_DOWN };
enum { WALK_BOTH, WALK_KEYBOARD, WALK_MOUSE };
struct { int mode = WALK_BOTH, seen = 0; int GetWalkMode() const { return mode; }
         int GetControlsNotice() const { return seen; }
         void SetControlsNotice(int version) { if (UserOptionTable::InRange(UserOptionTable::kControlsNotice, version)) seen = version; } } gUserSettings;
struct { bool touch = false; bool IsTouchHud() const { return touch; } } gWindow;
int SelectedNpc = -1, SelectedItem = -1, SelectedOperate = -1;
bool aiming, first, skillOn;
namespace FirstPerson { bool Aiming() { return aiming; } bool Showing() { return first; } }
struct { bool turns = false; bool MouseTurns() const { return turns; } } gCamera3D;
bool touring;
namespace CameraTour { bool Active() { return touring; } }
char MouseOnWindow;
namespace SkillToggle { bool IsActive() { return skillOn; } }
enum class ClientTextId { NoticeWalk, NoticePotion, NoticeView, NoticeTurn, NoticeTour };
struct { const char* Get(ClientTextId id) const { static const char* const t[] = { "walk", "potion", "view", "turn", "tour" }; return t[(int)id]; } } gClientText;
std::vector<std::string> chat;
void UIChatLogWindow_AddText(const char*, const char* text, int) { chat.push_back(text); }
std::set<int> held, tapped;
namespace Platform
{
struct IInput { std::int16_t KeyState(int key) { return (std::int16_t)((held.count(key) ? 0x8000 : 0) | (tapped.erase(key) ? 1 : 0)); } };
IInput& GetInput() { static IInput input; return input; }
}
'''

MAIN = r'''
using KeyboardControls::State;
State Read(bool blocked = false) { return KeyboardControls::Read(blocked); }
void Idle() { held.clear(); tapped.clear(); for (int i = 0; i < 8; ++i) Read(); }
bool Still(const State& s) { return s.moveX == 0 && s.moveY == 0 && !s.attack && !s.skill; }

void Walking()
{
    const struct { int key; float x, y; } keys[] = { { 'W', 0, -1 }, { 'S', 0, 1 }, { 'A', -1, 0 }, { 'D', 1, 0 } };
    for (const auto& key : keys) {
        Idle();
        held = { key.key };
        const State s = Read();
        Require(s.moveX == key.x && s.moveY == key.y && s.pressed, "WASD");
        Require(!Read().pressed, "se aprieta dos veces");
    }
    // Las flechas son de la cámara.
    for (const int arrow : { VK_LEFT, VK_UP, VK_RIGHT, VK_DOWN }) {
        Idle();
        held = { arrow }; tapped = { arrow };
        Require(Still(Read()) && !Read().pressed, "una flecha camina");
        held = { arrow, 'W' };
        const State s = Read();
        Require(s.moveX == 0 && s.moveY == -1, "una flecha tuerce el camino");
    }
    Idle(); held = { 'W', 'D' };
    Require(Read().moveX == 1 && Read().moveY == -1, "diagonal");
    held = { 'D' };
    Require(Read().moveY == -1, "soltar una diagonal cambia de lado");
    held = { 'W', VK_SHIFT };
    Require(Still(Read()), "con Shift camina");
    // Escribiendo en el chat no camina, ni al cerrarlo con la tecla apretada.
    Idle(); held = { 'W' };
    Require(Still(Read(true)) && Still(Read()), "camina con lo que se escribió");
    held.clear(); Read(); held = { 'W' };
    Require(Read().moveY == -1, "no vuelve a caminar");
    Idle(); gUserSettings.mode = WALK_MOUSE; held = { 'W', 'F' };
    Require(Still(Read()) && KeyboardControls::PotionKey(1) == 'W', "sólo mouse");
    gUserSettings.mode = WALK_BOTH;
    Require(KeyboardControls::PotionKey(1) == 'R', "la poción de la W");
    Idle();
}

// Con el mouse girando la cámara, el botón izquierdo es la F y el derecho la T.
void Buttons()
{
    using KeyboardControls::TakesButton;
    Idle();
    Require(!TakesButton(false, true) && !TakesButton(true, true) && KeyboardControls::GroundClickWalks(), "se come los clicks de siempre");
    aiming = first = true;
    Require(!TakesButton(false, true) && !TakesButton(true, true) && !KeyboardControls::GroundClickWalks(), "se come los de la primera persona");
    first = false; gCamera3D.turns = true;
    Require(!KeyboardControls::GroundClickWalks(), "el click al piso camina");
    for (const bool right : { false, true }) {
        const auto fights = [&](const State& s) { return right ? s.skill && !s.attack : s.attack && !s.skill; };
        Idle();
        Require(TakesButton(right, true), "no toma el botón");
        for (int i = 0; i < 20; ++i) Require(fights(Read()), "sostenido no pega");
        Require(TakesButton(right, false), "el juego ve soltar un botón que no vio apretar");
        Idle();
        Require(Still(Read()), "sigue pegando");
        // Apretado y soltado entre dos lecturas.
        TakesButton(right, true); TakesButton(right, false);
        Require(fights(Read()), "un click corto se pierde");
        Idle();
        Require(!TakesButton(right, false), "se come soltar un botón que no tomó");
        // Soltado después de que el cursor volvió.
        TakesButton(right, true); Read(); aiming = false;
        Require(TakesButton(right, false), "el juego ve soltar un botón que no vio apretar");
        aiming = true;
        Idle();
        Require(Still(Read()), "queda pegando");
    }
    // Lo que se clickea sigue siendo un click, y el skill encendido se apaga con el derecho.
    for (int* selected : { &SelectedNpc, &SelectedItem, &SelectedOperate }) {
        *selected = 3; Require(!TakesButton(false, true), "un NPC, un item o un objeto no se clickean"); *selected = -1;
    }
    skillOn = true; Require(!TakesButton(true, true) && TakesButton(false, true), "el skill encendido no se apaga"); skillOn = false;
    TakesButton(false, false);
    gUserSettings.mode = WALK_MOUSE;
    Require(!TakesButton(false, true) && KeyboardControls::GroundClickWalks(), "con sólo mouse el click es un click");
    gUserSettings.mode = WALK_BOTH; aiming = gCamera3D.turns = false;
    Idle();
}

// De paseo: WASD lleva la cámara en cualquier modo, también con Shift, y nada pelea.
void Tour()
{
    using KeyboardControls::TakesButton;
    for (const int mode : { WALK_BOTH, WALK_KEYBOARD, WALK_MOUSE }) {
        gUserSettings.mode = mode;
        Idle();
        touring = true; held = { 'W', VK_SHIFT, 'F', 'T' };
        State s = Read();
        Require(s.moveY == -1 && s.moveX == 0 && !s.attack && !s.skill, "la cámara no va hacia adelante");
        Require(KeyboardControls::PotionKey(1) == 'R', "la W lleva la cámara y toma la poción");
        // Al terminar, la W apretada no hace caminar al héroe ni toma la poción.
        held = { 'W' }; Read(); touring = false;
        for (int i = 0; i < 20; ++i) {
            Require(KeyboardControls::PotionKey(1) == 'R', "al terminar toma la poción");
            Require(Still(Read()), "al terminar el héroe camina");
        }
        held.clear(); Read(); held = { 'W' };
        s = Read();
        Require(mode == WALK_MOUSE ? Still(s) && KeyboardControls::PotionKey(1) == 'W' : s.moveY == -1, "no vuelve a lo de siempre");
        Idle();

        // Los botones, con el mouse girando: el juego no ve ni apretarlos ni soltarlos.
        touring = aiming = gCamera3D.turns = true;
        for (const bool right : { false, true }) {
            Require(TakesButton(right, true) && Still(Read()), "un botón pelea");
            touring = false;
            Require(Still(Read()) && Still(Read()), "un botón que venía apretado pelea al terminar");
            Require(TakesButton(right, false), "el juego ve soltar un botón que no vio apretar");
            touring = true;
        }
        // Con el cursor suelto: los clicks en una ventana son de ella, y en el mundo el
        // derecho no enciende el skill.
        aiming = false;
        MouseOnWindow = 1; Require(!TakesButton(false, true) && !TakesButton(true, true), "se come los clicks de una ventana");
        MouseOnWindow = 0; Require(!TakesButton(false, true) && TakesButton(true, true) && TakesButton(true, false), "el derecho enciende el skill");
        touring = gCamera3D.turns = false;
        Idle();
    }
    gUserSettings.mode = WALK_BOTH;
}

void Notices()
{
    const auto lines = [](int seen) {
        gUserSettings.seen = seen; chat.clear();
        for (int i = 0; i < 300; ++i) KeyboardControls::Notice();
        std::string all;
        for (const std::string& line : chat) all += line + " ";
        return all;
    };
    gWindow.touch = true; Require(lines(0) == "" && gUserSettings.seen == 0, "aviso en el teléfono"); gWindow.touch = false;
    Require(lines(0) == "walk potion view turn tour " && gUserSettings.seen == 3, "aviso al que no vio nada");
    Require(lines(1) == "turn tour " && gUserSettings.seen == 3, "aviso al que ya caminaba");
    Require(lines(2) == "tour " && gUserSettings.seen == 3, "aviso al que ya giraba");
    Require(lines(3) == "", "aviso repetido");
    gUserSettings.mode = WALK_MOUSE; Require(lines(0) == "turn tour ", "aviso con sólo mouse"); gUserSettings.mode = WALK_BOTH;
}

int main()
{
    Walking();
    Buttons();
    Tour();
    Notices();
    std::printf("KeyboardControls: WASD, flechas, botones con la X, paseo y avisos OK\n");
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=("Win32", "x64"), default="x64")
    parser.add_argument("--generator")
    args = parser.parse_args()
    source = (plain("src/app/config/OptionTable.h") + SERVICES + plain("src/game/core/KeyboardControls.h") + plain("src/game/core/KeyboardControls.cpp") + MAIN)
    with tempfile.TemporaryDirectory(prefix="mu-keyboard-") as temp:
        print(build_and_run(Path(temp) / "current", source, args), end="")


if __name__ == "__main__":
    main()
