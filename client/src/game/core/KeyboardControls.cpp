#include "stdafx.h"
#include "game/core/KeyboardControls.h"
#include "game/combat/SkillToggle.h"
#include "render/Camera3D.h"
#include "render/FirstPerson.h"
#include "app/config/UserSettings.h"
#include "app/core/Window.h"
#include "assets/text/ClientText.h"
#include "platform/IInput.h"
#include "functions.h"

namespace
{
// Al soltar una diagonal los dedos no se levantan juntos: la tecla que queda sola
// un instante no es una dirección nueva.
constexpr int ReleaseTicks = 3;
// Un toque corto de F o T alcanza para un golpe: el objetivo se elige recién en
// el tick siguiente.
constexpr int TapTicks = 4;
constexpr int NoticeTicks = 100;     // 4 s
constexpr int NoticeVersion = 2;     // el último aviso: 1, WASD; 2, las flechas giran

int  s_x = 0, s_y = 0;           // dirección que vale ahora
int  s_releasing = 0;
bool s_held[4] = {};             // arriba, abajo, izquierda, derecha
bool s_attackHeld = false, s_skillHeld = false;
int  s_attackTap = 0, s_skillTap = 0;
bool s_attackIsNewer = false;    // lo último que se apretó: F o T, o caminar
bool s_waitRelease = false;
// Los botones del mouse que pelean: izquierdo y derecho.
struct { bool held = false, pressed = false; } s_buttons[2];

// Sostenida, o apretada y soltada desde la lectura anterior.
bool Key(int key)
{
    const int16_t state = Platform::GetInput().KeyState(key);
    return (state & 0x8000) != 0 || (state & 1) != 0;
}

bool Button(bool right)
{
    auto& button = s_buttons[right];
    const bool down = button.held || button.pressed;
    button.pressed = false;
    return down;
}

void Clear()
{
    s_x = s_y = s_releasing = 0;
    s_attackTap = s_skillTap = 0;
    s_attackIsNewer = false;
}
}

bool KeyboardControls::Enabled()
{
    return gUserSettings.GetWalkMode() != WALK_MOUSE && !gWindow.IsTouchHud();
}

bool KeyboardControls::GroundClickWalks()
{
    return !Enabled() || (gUserSettings.GetWalkMode() != WALK_KEYBOARD && !FirstPerson::Showing() && !FirstPerson::Aiming());
}

bool KeyboardControls::TakesButton(bool right, bool down)
{
    auto& button = s_buttons[right];
    if (!down) { const bool taken = button.held; button.held = false; return taken; }
    if (!Enabled() || !FirstPerson::Aiming() || !gCamera3D.MouseTurns()) return false;
    // En la mira, un NPC, un item o un objeto se clickean como siempre; y el skill
    // encendido se apaga con el botón que lo encendió.
    if (!right && (SelectedNpc != -1 || SelectedItem != -1 || SelectedOperate != -1)) return false;
    if (right && SkillToggle::IsActive()) return false;
    button.held = button.pressed = true;
    return true;
}

void KeyboardControls::Notice()
{
    static int ticks = 0;
    const int seen = gUserSettings.GetControlsNotice();
    if (gWindow.IsTouchHud() || seen >= NoticeVersion || ++ticks < NoticeTicks) return;
    // El que ya vio el primero sólo se entera de lo que cambió.
    if (seen < 1 && Enabled())
        for (ClientTextId line : { ClientTextId::NoticeWalk, ClientTextId::NoticePotion, ClientTextId::NoticeView })
            UIChatLogWindow_AddText("", gClientText.Get(line), 1);
    UIChatLogWindow_AddText("", gClientText.Get(ClientTextId::NoticeTurn), 1);
    gUserSettings.SetControlsNotice(NoticeVersion);
}

int KeyboardControls::PotionKey(int slot)
{
    static const int keys[3] = { 'Q', 'W', 'E' };
    return slot == 1 && Enabled() ? 'R' : keys[slot];
}

bool KeyboardControls::AssigningPotion()
{
    int16_t held = Platform::GetInput().KeyState(VK_CONTROL);
#ifdef __EMSCRIPTEN__
    held |= Platform::GetInput().KeyState(VK_SHIFT);
#endif
    return (held & 0x8000) != 0;
}

KeyboardControls::State KeyboardControls::Read(bool blocked)
{
    State state;
    if (!Enabled()) { Clear(); s_waitRelease = false; return state; }

    // Se leen siempre, también con el chat abierto: una letra escrita no debe
    // quedar pendiente hasta cerrarlo.
    const bool now[4] = { Key('W'), Key('S'), Key('A'), Key('D') };
    const bool attack = Key('F') | Button(false), skill = Key('T') | Button(true);
    bool any = false;
    for (int i = 0; i < 4; ++i) {
        state.pressed = state.pressed || (now[i] && !s_held[i]);
        s_held[i] = now[i];
        any = any || now[i];
    }
    const bool attackPressed = attack && !s_attackHeld, skillPressed = skill && !s_skillHeld;
    s_attackHeld = attack;
    s_skillHeld = skill;

    if (blocked) { Clear(); s_waitRelease = any; return State{}; }
    // La que venía apretada de antes de cerrar un chat o de abrir una tienda no
    // camina: hay que soltarla.
    if (s_waitRelease) {
        if (any && !state.pressed) return State{};
        s_waitRelease = false;
    }

    // Con Shift el héroe se queda en su lugar, como con el click del original.
    const bool stay = (Platform::GetInput().KeyState(VK_SHIFT) & 0x8000) != 0;
    const int x = stay ? 0 : (int)now[3] - (int)now[2], y = stay ? 0 : (int)now[1] - (int)now[0];
    const bool oneReleased = (x != 0) != (y != 0) && s_x != 0 && s_y != 0 && (x == s_x || y == s_y);
    if (!oneReleased || ++s_releasing >= ReleaseTicks) {
        s_x = x;
        s_y = y;
        s_releasing = 0;
    }

    if (attackPressed) s_attackTap = TapTicks;
    if (skillPressed) s_skillTap = TapTicks;
    state.skill = skill || s_skillTap > 0;
    state.attack = !state.skill && (attack || s_attackTap > 0);
    if (s_attackTap > 0) --s_attackTap;
    if (s_skillTap > 0) --s_skillTap;

    // Caminar y atacar a la vez: manda lo último que se apretó.
    if (state.pressed) s_attackIsNewer = false;
    if (attackPressed || skillPressed) s_attackIsNewer = true;
    if (s_x != 0 || s_y != 0) {
        if ((state.attack || state.skill) && s_attackIsNewer) return state;
        state.attack = state.skill = false;
        state.moveX = (float)s_x;
        state.moveY = (float)s_y;
    }
    return state;
}
