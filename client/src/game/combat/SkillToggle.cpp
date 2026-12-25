#include "stdafx.h"
#include "game/combat/SkillToggle.h"
#include "game/core/AutoWalk.h"
#include "game/core/DirectWalk.h"
#include "game/core/MapManager.h"
#include "platform/ITimer.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"

namespace
{
constexpr DWORD ClickMs = 500;       // más largo es mantener el botón
constexpr DWORD SettleMs = 500;      // un doble click cuenta como uno
constexpr DWORD HeldClickMs = 1500;

bool  s_on = false;
int   s_map = -1;
DWORD s_changeTick = 0;
bool  s_pressed = false;             // click en curso
bool  s_pressedOn = false;           // empezó con el skill encendido
DWORD s_pressTick = 0;
int   s_pressTarget = -1;            // a quién se atacaba al empezar
int   s_target = -1;                 // objetivo actual y desde cuándo
DWORD s_targetTick = 0;
bool  s_clickHeld = false;           // click al piso pendiente
DWORD s_clickTick = 0;

DWORD Now() { return Platform::GetTimer().Ticks(); }

int CurrentSkillType()
{
    if (!Hero || !CharacterAttribute) return 0;
    const BYTE slot = AsCharacter(Hero)->CurrentSkill;
    return slot < 20 ? ((const BYTE*)CharacterAttribute)[87 + slot] : 0;
}

bool IsRepeatable(int skill)
{
    switch (skill) {
    case 0:                                   // sin skill
    case 6: case 15:                          // teleport, teleport de party
    case 16: case 18:                         // escudo de mana, defensa
    case 26: case 27: case 28: case 48:       // cura, mejoras de elfa y de DK
        return false;
    default:
        return skill < 30 || skill > 40;      // invocaciones
    }
}

// Los que se lanzan sin objetivo.  El 13 (Blast) es de área pero cae sobre uno.
bool IsArea(int skill)
{
    switch (skill) {
    case 5: case 8: case 9: case 10: case 12: case 14:
    case 24: case 41: case 42: case 52: case 55: case 56:
        return true;
    default:
        return false;
    }
}

bool CanCast()
{
    if (!Hero) return false;
    const CHARACTER* hero = AsCharacter(Hero);
    return hero->Dead == 0 && hero->SafeZone == 0;
}
}

bool SkillToggle::OnRightDown()
{
    s_pressed = false;
    if (SceneFlag != 5 || MouseOnWindow || !IsRepeatable(CurrentSkillType())) return true;

    const DWORD now = Now();
    if (now - s_changeTick < SettleMs) {
        // Quien repite el click seguido lo quiere puesto: no se alterna.
        if (s_on) s_changeTick = now;
        return false;
    }
    s_pressed = true;
    s_pressedOn = s_on;
    s_pressTick = now;
    // Uno recién tomado al pasar el cursor cuenta como nuevo: el click que le
    // sigue es la orden de atacarlo, no la de apagar.
    s_pressTarget = now - s_targetTick > ClickMs ? s_target : -1;
    return true;
}

void SkillToggle::OnRightUp()
{
    if (!s_pressed) return;
    s_pressed = false;
    const DWORD now = Now();
    if (s_pressedOn) {
        s_changeTick = now;
        // Con el botón apretado el objetivo es el que está bajo el cursor.
        if (!IsArea(CurrentSkillType()) && SelectedCharacter != -1
            && SelectedCharacter != s_pressTarget && CheckAttack())
            return;
        TurnOff();
    } else {
        if (now - s_pressTick > ClickMs || !CanCast() || !IsRepeatable(CurrentSkillType())) return;
        s_on = true;
        s_map = (int)gMapManager.GetCurrentMap();
        s_changeTick = now;
        s_target = SelectedCharacter;
        s_targetTick = now;
    }
    PlayBuffer(0x19, 0, 0);
}

bool SkillToggle::IsActive()
{
    if (!s_on) return false;
    if (!CanCast() || (int)gMapManager.GetCurrentMap() != s_map) {
        TurnOff();
        return false;
    }
    if (SelectedCharacter != s_target) {
        s_target = SelectedCharacter;
        s_targetTick = Now();
    }
    if (IsRepeatable(CurrentSkillType())) return true;
    // En pausa mientras hay elegido uno de a uno: sin esto el ataque automático
    // lanzaría solo el teleport sobre el objetivo que quedó fijado.
    if ((int)Attacking == 2) Attacking = -1;
    return false;
}

void SkillToggle::TurnOff()
{
    s_on = false;
    s_pressed = false;
    s_clickHeld = false;
    // Sin esto el ataque automático seguiría con el objetivo fijado.
    if ((int)Attacking == 2) {
        Attacking = -1;
        SelectedCharacter = -1;
    }
}

bool SkillToggle::CanRepeat() { return IsRepeatable(CurrentSkillType()); }

bool SkillToggle::FollowsCursor()
{
    return IsActive() && IsArea(CurrentSkillType());
}

bool SkillToggle::IsWaiting()
{
    return WarehouseOpened != 0 || TradeOpened != 0
        || MouseLButton != 0 || MouseLButtonPush != 0
        || (s_clickHeld && Now() - s_clickTick <= HeldClickMs)
        || (Hero && AsCharacter(Hero)->Movement != 0)
        || DirectWalk::Wanted()
        || gAutoWalk.IsActive();
}

void SkillToggle::HoldClick()
{
    if (!IsActive()) return;
    if (!s_clickHeld) s_clickTick = Now();
    s_clickHeld = true;
}

bool SkillToggle::RetryClick()
{
    // Sobre una ventana se descarta: ahí sería un click en sus botones.
    if (s_clickHeld && (!IsActive() || MouseOnWindow || Now() - s_clickTick > HeldClickMs))
        s_clickHeld = false;
    return s_clickHeld;
}

void SkillToggle::ClickDone() { s_clickHeld = false; }
