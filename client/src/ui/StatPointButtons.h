#pragma once

// DESVIACION: botones de puntos de la ventana de personaje.  En cada fila, el
// [+] del original y a su derecha uno ancho que suma de a 100, o los puntos que
// queden.  El click de los dos está en CharacterInfo_HitTest (UI_PanelInput).
namespace StatPointButtons
{
    constexpr int BulkAmount = 100;

    // Relativo a CharacterInfoStartX/Y.  El original tiene el [+] en x 125; va 7
    // más a la izquierda para que el ancho termine en 177, como la caja de
    // resets, y no tape el marco de la ventana.
    constexpr int PlusX = 118, PlusWidth = 24;
    constexpr int BulkX = 145, BulkWidth = 32;
    constexpr int FirstRowY = 115, RowStep = 60, Height = 24;

    // Con menos de 100 puntos libres se usan los que quedan.
    constexpr int BulkPoints(int available)
    {
        return available < BulkAmount ? available : BulkAmount;
    }

    // Dibuja los dos botones de la fila `row` (0 a 3) de la ventana que empieza
    // en panelX, panelY.  Sin puntos libres quedan apagados.
    void Draw(int panelX, int panelY, int row, int available);

    // Suma `amount` puntos de una vez.  stat: 0 fuerza, 1 agilidad, 2 vitalidad,
    // 3 energía.  Va por el comando del server (/str, /agi, /vit, /ene): el
    // F3/06 sólo suma de a uno.
    void Send(int stat, int amount);
}
