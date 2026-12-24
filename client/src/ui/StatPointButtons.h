#pragma once

// Botones "+100" de la ventana de personaje, a la derecha de cada [+].  Los
// usan el dibujo (HUD_Pass6) y el hit-test (UI_PanelInput).
namespace StatPointButtons
{
    constexpr int BulkAmount = 100;
    constexpr int BulkX = 152;      // relativo a CharacterInfoStartX; el [+] termina en 149
    constexpr int BulkWidth = 30;
    constexpr int BulkHeight = 24;  // el alto del [+]

    // Con menos de 100 puntos libres se usan los que quedan.
    constexpr int BulkPoints(int available)
    {
        return available < BulkAmount ? available : BulkAmount;
    }

    // Suma `amount` puntos de una vez.  stat: 0 fuerza, 1 agilidad, 2 vitalidad,
    // 3 energía.  Va por el comando del server (/str, /agi, /vit, /ene): el
    // F3/06 sólo suma de a uno.
    void Send(int stat, int amount);
}
