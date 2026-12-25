#pragma once
// WalkDirection.h — cuentas de caminar en una dirección de la pantalla (teclado,
// mando y joystick táctil).  Sin nada del juego: las prueba tests/WalkDirection.py.
#include <cmath>

namespace WalkDirection
{
// Casillas que se avanzan hacia un lado.
struct Step { int x, y; };
inline bool operator==(Step a, Step b) { return a.x == b.x && a.y == b.y; }
inline bool operator!=(Step a, Step b) { return !(a == b); }

inline float Wrap360(float angle)
{
    angle = std::fmod(angle, 360.0f);
    return angle < 0.0f ? angle + 360.0f : angle;
}

// Separación entre dos ángulos, 0..180.
inline float Apart(float a, float b)
{
    const float d = Wrap360(a - b);
    return d > 180.0f ? 360.0f - d : d;
}

// El ángulo del juego (CreateAngle) hacia (x, y): 0 hacia -y, 90 hacia +x.
inline float AngleOf(float x, float y)
{
    return Wrap360(std::atan2(y, x) * 57.29578f + 90.0f);
}

// Hacia dónde mira (OBJECT::Angle[2]) quien va hacia (x, y) de la pantalla, con
// la y hacia abajo.  cameraYaw es CameraAngle[2].
//
// DESVIACION: IDA gira al héroe con 405 y 315 fijos, que son la cámara del 0.97k
// a -45 grados.  Con la cámara girada (F10) miraba y caminaba hacia otro lado.
inline float OnScreen(float x, float y, float cameraYaw)
{
    return Wrap360(180.0f - cameraYaw - AngleOf(x, y));
}

// La cuenta de IDA (MoveHero, el 405): toCenter es el ángulo, en grados enteros,
// desde el cursor hasta el héroe.  Con la cámara a -45 da lo mismo que el original.
inline int TowardCursor(int toCenter, float cameraYaw)
{
    return ((int)std::lround(Wrap360(-cameraYaw)) + 360 - toCenter) % 360;
}

// El 315 de IDA en el giro de la cabeza hacia el cursor.
inline int HeadOffset(float cameraYaw) { return (int)std::lround(Wrap360(cameraYaw)); }

// La vecina hacia la que mira `facing`.  Las 8 en orden de giro.
constexpr Step Neighbors[8] = { { 0, -1 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 } };
inline Step Neighbor(float facing) { return Neighbors[(int)std::lround(Wrap360(facing) / 45.0f) & 7]; }
inline Step Turned(Step step, int eighths)
{
    return Neighbor(AngleOf((float)step.x, (float)step.y) + 45.0f * eighths);
}

// Dirección de un tramo de `Length` casillas, de 16 posibles: las 8 vecinas y las
// del medio.  Con el teclado y la cámara del 0.97k son siempre vecinas.
constexpr int Length = 3;
inline Step Toward(float facing)
{
    constexpr Step directions[16] = {
        { 0, -3 }, { 1, -3 }, { 3, -3 }, { 3, -1 }, { 3, 0 }, { 3, 1 }, { 3, 3 }, { 1, 3 },
        { 0, 3 }, { -1, 3 }, { -3, 3 }, { -3, 1 }, { -3, 0 }, { -3, -1 }, { -3, -3 }, { -1, -3 } };
    Step best = directions[0];
    float bestApart = 1000.0f;
    for (const Step d : directions) {
        const float apart = Apart(AngleOf((float)d.x, (float)d.y), facing);
        if (apart < bestApart) { bestApart = apart; best = d; }
    }
    return best;
}

// Casillas avanzadas después de `count` pasos hacia `toward`.
inline Step After(Step toward, int count)
{
    return { (int)std::lround(toward.x * count / (float)Length), (int)std::lround(toward.y * count / (float)Length) };
}

// Camino de hasta `Length` casillas desde (x, y).  open(x, y): se puede pisar.
// Una casilla cerrada se esquiva a 45 grados, hacia el lado desde donde se puede
// retomar la dirección: el héroe se desliza por la pared en vez de clavarse, y
// nunca se aleja.  Como el A* del juego, en diagonal no pasa entre dos cerradas.
// Llena pathX/pathY con la casilla de salida y las que siguen, y devuelve cuántas
// son (1: no hay lugar para ese lado).
template <class Open>
int Route(int x, int y, Step toward, Open open, unsigned char* pathX, unsigned char* pathY)
{
    const auto passes = [&](int fromX, int fromY, Step step) {
        const int toX = fromX + step.x, toY = fromY + step.y;
        if (toX < 0 || toX > 255 || toY < 0 || toY > 255 || !open(toX, toY)) return false;
        return step.x == 0 || step.y == 0 || open(toX, fromY) || open(fromX, toY);
    };
    int count = 1;
    pathX[0] = (unsigned char)x;
    pathY[0] = (unsigned char)y;
    for (int i = 1; i <= Length; ++i) {
        const Step before = After(toward, i - 1), now = After(toward, i);
        Step step{ now.x - before.x, now.y - before.y };
        if (!passes(x, y, step)) {
            const Step left = Turned(step, -1), right = Turned(step, 1);
            const bool canLeft = passes(x, y, left), canRight = passes(x, y, right);
            if (!canLeft && !canRight) break;
            const bool leftGoesOn = canLeft && passes(x + left.x, y + left.y, step);
            const bool rightGoesOn = canRight && passes(x + right.x, y + right.y, step);
            step = leftGoesOn != rightGoesOn ? (leftGoesOn ? left : right) : (canLeft ? left : right);
        }
        x += step.x;
        y += step.y;
        pathX[count] = (unsigned char)x;
        pathY[count] = (unsigned char)y;
        ++count;
    }
    return count;
}
}
