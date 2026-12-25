#include <cstdint>
// Cursor_Render.cpp

#include "stdafx.h"
#include "render/Gfx.h"
#include "render/CameraTour.h"
#include "render/FirstPerson.h"
#include "assets/text/ClientText.h"
#include "platform/Text.h"
#include "globals.h"
#include "functions.h"

extern "C" SIZE* __cdecl RenderCenteredText(int x, int y, const char* text);

namespace {
// DESVIACION: la mira de la primera persona (FirstPerson.h): un punto y cuatro
// rayas con borde oscuro, que se ven sobre la nieve y de noche.  Roja sobre un
// monstruo que se puede atacar.
void Crosshair_Render(float x, float y, bool enemy)
{
    EnableAlphaTest(true);
    // Medio píxel de 640 x 480: más fina, en una ventana chica no se dibuja.
    constexpr float inner = 3.0f, outer = 8.0f, half = 0.5f, border = 0.5f;
    const float bars[5][4] = {
        { -half, -half, half, half }, { -outer, -half, -inner, half }, { inner, -half, outer, half },
        { -half, -outer, half, -inner }, { -half, inner, half, outer } };
    for (int pass = 0; pass < 2; ++pass) {
        const float grow = pass == 0 ? border : 0.0f;
        if (pass == 0) Gfx::Color4f(0.0f, 0.0f, 0.0f, 0.55f);
        else if (enemy) Gfx::Color4f(1.0f, 0.25f, 0.2f, 1.0f);
        else Gfx::Color4f(1.0f, 1.0f, 1.0f, 0.9f);
        for (const auto& bar : bars)
            GL_DrawRect(x + bar[0] - grow, y + bar[1] - grow, bar[2] - bar[0] + 2 * grow, bar[3] - bar[1] + 2 * grow);
    }
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
    GL_ResetState();
}

void Hint_Render(int y, const char* hint)
{
    const DWORD back = m_dwBackColor, text = m_dwTextColor;
    HGDIOBJ oldFont = gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    EnableAlphaTest(true);
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
    m_dwBackColor = 0xA0000000u;
    m_dwTextColor = 0xFFFFFFFFu;
    RenderCenteredText(320, y, hint);
    m_dwBackColor = back;
    m_dwTextColor = text;
    gFont.SelectFont(gFont.GetTextDC(), oldFont);
    GL_ResetState();
}
}

// IDA: RenderCursor @ 0x004BFFA0 — Cursor_Render.
// Draws the in-game mouse cursor sprite. Sprite ID selected by:
//   game_substate, hovered entity type, cursor-mode flags (DAT_00559C48/4C/50/54).
// Uses FUN_005125A0(sprite_id, x, y, 24, 24, u, v, 1, 1) for fixed sprites,
// or GL_DrawRotatedRect for animated/colored variants.
// Cursor offset = _DAT_0055264C from mouse pos (DAT_083A427C/78).
// Port 1:1 de IDA `RenderCursor`.
// Decisión de sprite por prioridad:
//   SelectedItem       → bitmap 5   (item ground)
//   SelectedNpc        → bitmap 6   (NPC, animación 3×2 uv via u/v)
//   SelectedOperate    → bitmap 8 (world match) / 9 (genérico)
//   !Hero.dead && SelectedCharacter:
//       CheckAttack && !MouseOnWindow → bitmap 4 (attack target)
//       else                          → bitmap 2 (arrow, LABEL_43)
//   RepairEnable == 1  → bitmap 7
//   RepairEnable == 2  → bitmap 7 (animado, sin(WorldTime*0.02))
//   !MouseLButton      → bitmap 2 (arrow, LABEL_43)
//   MouseLButton && DontMove  → bitmap 10
//   MouseLButton && !DontMove → bitmap 3 (move)
//
// NULL-guard sobre Hero (DAT_07abf5d8): en el original el crash acá era
// imposible porque SelectedCharacter=-1 en login y Hero siempre apuntaba a
// una entidad válida in-game; acá Hero=NULL en login si aún no se asignó.
// IDA: RenderCursor
void __cdecl Cursor_Render(void) {
    if (TouchControls_CursorHidden()) return;
    // DESVIACION: de paseo (CameraTour.h), por dónde va y cómo se vuelve.
    if (CameraTour::Active()) {
        const float* at = CameraTour::Focus();
        char hint[160];
        Platform::TextFormatSecure(hint, gClientText.Get(ClientTextId::TourHint), (int)(at[0] * 0.01f), (int)(at[1] * 0.01f));
        Hint_Render(84, hint);    // debajo de los seis renglones de mensajes del sistema
    }
    GL_SetBlendSrcOver('\x01');  // EnableAlphaTest(1)
    Gfx::Color3f(1.0f, 1.0f, 1.0f);

    int u_bits = 0, v_bits = 0;
    // Frame = (int64)(WorldTime * 0.01) % 6  — IDA lo emite con std::int64_t cast explícito.
    // Ojo: se multiplica el FLOAT y recien despues se convierte a std::int64_t.  Castear
    // a `int` antes satura cuando WorldTime (timeGetTime) pasa 2^31 ms (~24.8 dias
    // de uptime de la maquina) y el frame queda clavado.
    int frame = (int)(long long)((double)WorldTime * 0.0099999998) % 6;
    if (frame == 1 || frame == 3 || frame == 5) u_bits = 0x3F000000;  // 0.5f
    if (frame == 2 || frame == 3 || frame == 4) v_bits = 0x3F000000;  // 0.5f

    // DESVIACION: atacando con las teclas o el mando, MouseX/MouseY quedan sobre
    // el héroe; el puntero se dibuja donde está, y sin apuntar a nadie.
    int mouseX = (int)MouseX, mouseY = (int)MouseY;
    const bool away = PadControls_CursorAway(mouseX, mouseY);
    float cx = (float)mouseX - 2.0f;  // MouseX - 2
    float cy = (float)mouseY - 2.0f;  // MouseY - 2

    // DESVIACION: en primera persona, la mira y a su lado el icono que tendría el
    // cursor; sin nada que señalar, sólo la mira.  De paseo no hay a qué apuntar.
    const bool aiming = FirstPerson::Aiming();
    if (aiming && CameraTour::Active()) return;
    if (aiming) {
        Crosshair_Render((float)mouseX, (float)mouseY, Hero != NULL && SelectedCharacter != -1
            && *(char*)&((CHARACTER*)(uintptr_t)(Hero))->SafeZone == '\0' && (char)CheckAttack() != '\0');
        cx += 10.0f;
        cy += 10.0f;
        GL_SetBlendSrcOver('\x01');
        Gfx::Color3f(1.0f, 1.0f, 1.0f);
    } else if (FirstPerson::WaitsClick()) {
        // El mouse quedó suelto (Esc, cambiar de pestaña).
        Hint_Render(262, gClientText.Get(ClientTextId::ClickToLook));
        GL_SetBlendSrcOver('\x01');
        Gfx::Color3f(1.0f, 1.0f, 1.0f);
    }

    // ── LABEL_43: default arrow cursor ───────────────────────────────────────
    auto draw_arrow = [&](){
        if (aiming) return;
        GL_DrawTexture(2, cx, cy, 24.0f, 24.0f, 0.0f, 0.0f, 1.0f, 1.0f, '\x01', '\x01');
    };

    // Error message o diálogo bloqueante → arrow
    if (away || DAT_07eaa14c != 0 || ErrorMessage != MESSAGE_NONE) { draw_arrow(); return; }

    // SelectedItem (hover sobre ítem en el piso)
    if (SelectedItem != -1) {
        GL_DrawTexture(5, cx, cy, 24.0f, 24.0f, 0.0f, 0.0f, 1.0f, 1.0f, '\x01', '\x01');
        return;
    }
    // SelectedNpc (hover sobre NPC) — UV animado 3×2
    if (SelectedNpc != -1) {
        GL_DrawTexture(6, cx, cy, 24.0f, 24.0f,
                     *(float*)&u_bits, *(float*)&v_bits, 0.5f, 0.5f, '\x01', '\x01');
        return;
    }
    // SelectedOperate (hover sobre objeto interactivo del mundo)
    if (SelectedOperate != -1) {
        // Match per-World contra el type-code de la entidad; fallback bitmap 9.
        // World aquí actúa como `World` en IDA; puede no coincidir 100%
        // con nuestra interpretación de sub-state pero no afecta el default.
        // Guard (no esta en IDA): SelectedOperate lo deja el picker del frame
        // anterior; si el objeto se libero en el medio el puntero queda colgado.
        const int nOperates = (int)(sizeof(DAT_083a2370) / 0xc);
        const intptr_t operObj   = ((int)SelectedOperate >= 0 && (int)SelectedOperate < nOperates)
                            ? g_OperateObjects[SelectedOperate] : 0;
        if (operObj == 0) {
            // LABEL_43 de IDA: flecha por defecto.
            GL_DrawTexture(2, cx, cy, 24.0f, 24.0f, 0.0f, 0.0f, 1.0f, 1.0f, '', '');
            return;
        }
        short cls = *(short*)(operObj + 2);
        int world = gMapManager.GetCurrentMap();
        bool match = false;
        if      (world == 0) match = (cls == 133);
        else if (world == 1) match = (cls == 60);
        else if (world == 2) match = (cls == 91);
        else if (world == 3) match = (cls == 38);
        if (match) GL_DrawTexture(8, cx, cy, 24.0f, 24.0f, 0.0f, 0.0f, 1.0f, 1.0f, '\x01', '\x01');
        else       GL_DrawTexture(9, cx, cy, 24.0f, 24.0f, 0.0f, 0.0f, 1.0f, 1.0f, '\x01', '\x01');
        return;
    }
    // Hover sobre char vivo + SelectedCharacter → attack crosshair o arrow
    // NULL-guard: en login Hero=NULL y SelectedCharacter=-1, así que el branch
    // se saltea; el guard sólo protege contra misconfig.
    if (Hero != NULL &&
        *(char*)&((CHARACTER*)(uintptr_t)(Hero))->SafeZone == '\0' &&
        SelectedCharacter != -1)
    {
        if ((char)CheckAttack() != '\0' && MouseOnWindow == '\0') {
            GL_DrawTexture(4, cx, cy, 24.0f, 24.0f, 0.0f, 0.0f, 1.0f, 1.0f, '\x01', '\x01');
        } else {
            draw_arrow();
        }
        return;
    }
    // Repair active (modo taladro del smith)
    if (RepairEnable_0 == 1) {
        GL_DrawTexture(7, cx, cy, 24.0f, 24.0f, 0.0f, 0.0f, 1.0f, 1.0f,
                     RepairEnable_0, RepairEnable_0);
        return;
    }
    if (RepairEnable_0 == 2) {
        float10 fv = fsin((float10)(long long)WorldTime * (float10)0.02f);
        if (fv <= (float10)FloatZero) {
            GL_DrawRotatedRect(7, (float)(int)MouseX + 5.0f,
                            (float)(int)MouseY + 18.0f,
                         24.0f, 24.0f, 0x42340000);
        } else {
            GL_DrawRotatedRect(7, (float)(int)MouseX + 10.0f,
                            (float)(int)MouseY + 10.0f,
                         24.0f, 24.0f, 0);
        }
        return;
    }
    // Sin LMB → arrow. Con LMB → move (3) / DontMove (10).
    if (MouseLButton == 0 || aiming) { draw_arrow(); return; }
    if (DontMove != 0)
        GL_DrawTexture(10, cx, cy, 24.0f, 24.0f, 0.0f, 0.0f, 1.0f, 1.0f, '\x01', '\x01');
    else
        GL_DrawTexture(3,  cx, cy, 24.0f, 24.0f, 0.0f, 0.0f, 1.0f, 1.0f, '\x01', '\x01');
}
