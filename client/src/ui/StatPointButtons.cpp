// StatPointButtons.cpp
// Dibujo de los botones de puntos de la ventana de personaje.
#include "stdafx.h"
#include "ui/StatPointButtons.h"
#include "globals.h"
#include "functions.h"
#include "platform/Text.h"
#include "render/BufferedDraw.h"

namespace {

// Los archivos llevan este orden: Level_plus01..04 y Level_wide01..04.  Los
// slots son los de [images] en Content/interface/textures.toml; 288 y 289 son
// los del original, que también usa el minimapa.
enum State { Normal, Pressed, Hover, Disabled };
constexpr int PlusTexture[] = { 288, 289, 1521, 1522 };
constexpr int WideTexture[] = { 1523, 1524, 1525, 1526 };

// Level_digits: los signos "+0123456789" en columnas de 11x16 (5.5x8 en la
// interfaz, a la escala de los botones) y una fila por color.
constexpr int   DigitsTexture = 1527;
constexpr float DigitWidth = 5.5f, DigitHeight = 8.0f;
constexpr float DigitU = 11.0f / 128.0f, DigitV = 16.0f / 64.0f;

// Se ve apretado mientras el botón del mouse está abajo.  El original miraba
// MouseLButtonPop, que queda en 1 después de soltar.
State StateAt(float x, float y, float width, int available)
{
    if (available <= 0) return Disabled;
    const float mouseX = (float)(int)MouseX, mouseY = (float)(int)MouseY;
    if (mouseX < x || mouseX >= x + width ||
        mouseY < y || mouseY >= y + (float)StatPointButtons::Height) return Normal;
    return MouseLButton ? Pressed : Hover;
}

float Advance(char sign) { return sign == '+' ? 5.43f : 5.17f; }

// "+N" centrado en el botón ancho.
void DrawAmount(float x, float y, State state, int amount)
{
    char text[16];
    Platform::TextFormat(text, "+%d", amount);
    float width = 0.0f;
    for (const char* sign = text; *sign; ++sign) width += Advance(*sign);

    x += ((float)StatPointButtons::BulkWidth - width) * 0.5f;
    y += state == Pressed ? 8.9f : 8.3f;
    const float v = (state == Hover ? 1.0f : state == Disabled ? 2.0f : 0.0f) * DigitV;
    for (const char* sign = text; *sign; ++sign) {
        const int column = *sign == '+' ? 0 : *sign - '0' + 1;
        GL_DrawTexture(DigitsTexture, x + (Advance(*sign) - DigitWidth) * 0.5f, y, DigitWidth, DigitHeight,
                       (float)column * DigitU, v, DigitU, DigitV, 1, 1);
        x += Advance(*sign);
    }
}

} // namespace

void StatPointButtons::Draw(int panelX, int panelY, int row, int available)
{
    const float plusX = (float)(panelX + PlusX), bulkX = (float)(panelX + BulkX);
    const float y = (float)(panelY + FirstRowY + RowStep * row);
    const State plus = StateAt(plusX, y, (float)PlusWidth, available);
    const State bulk = StateAt(bulkX, y, (float)BulkWidth, available);

    EnableAlphaTest(true);
    BufferedDraw::Color3f(1.0f, 1.0f, 1.0f);
    GL_DrawTexture(PlusTexture[plus], plusX, y, (float)PlusWidth, (float)Height, 0.0f, 0.0f, 0.75f, 0.75f, 1, 1);
    GL_DrawTexture(WideTexture[bulk], bulkX, y, (float)BulkWidth, (float)Height, 0.0f, 0.0f, 1.0f, 0.75f, 1, 1);
    DrawAmount(bulkX, y, bulk, available > 0 ? BulkPoints(available) : BulkAmount);
}
