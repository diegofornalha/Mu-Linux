#pragma once
// WalkDirection.h — cuentas de caminar en una dirección de la pantalla (teclado,
// mando y joystick táctil).  Sin nada del juego: las prueba tests/WalkDirection.py.
#include <cmath>
#include <initializer_list>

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
// a -45 grados.  Con la cámara girada (Camera3D.h) miraba y caminaba hacia otro lado.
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

// El paso siguiente para ir hacia `facing`: de las dos vecinas que lo encierran, la
// que deja al héroe más cerca de la recta.  side: cuánto está a un costado de ella
// (en casillas, hacia la derecha), y queda actualizado.  Así los pasos se compensan
// y se camina hacia cualquier ángulo sin torcerse.  Con el teclado y la cámara del
// 0.97k es siempre la misma vecina.
inline Step Along(float facing, float& side)
{
    const float angle = facing * 0.017453292f, rightX = std::cos(angle), rightY = std::sin(angle);
    const int eighth = (int)(Wrap360(facing) / 45.0f);
    Step best = Neighbors[eighth & 7];
    float bestSide = 1000.0f;
    for (int i = 0; i < 2; ++i) {
        const Step step = Neighbors[(eighth + i) & 7];
        const float after = side + step.x * rightX + step.y * rightY;
        if (std::fabs(after) < std::fabs(bestSide)) { best = step; bestSide = after; }
    }
    side = bestSide;
    return best;
}

// Camino de hasta `Length` casillas desde (x, y).  open(x, y): se puede pisar.
// Una casilla cerrada se esquiva hacia el lado que menos se aparta y desde donde se
// puede retomar la dirección: el héroe se desliza por la pared en vez de clavarse, y
// nunca se aleja.  Como el A* del juego, en diagonal no pasa entre dos cerradas.
// Llena pathX/pathY con la casilla de salida y las que siguen, y sides con el `side`
// de cada una (ver Along), y devuelve cuántas son (1: no hay lugar para ese lado).
constexpr int Length = 3;
template <class Open>
int Route(int x, int y, float facing, float side, Open open, unsigned char* pathX, unsigned char* pathY, float* sides)
{
    const auto passes = [&](int fromX, int fromY, Step step) {
        const int toX = fromX + step.x, toY = fromY + step.y;
        if (toX < 0 || toX > 255 || toY < 0 || toY > 255 || !open(toX, toY)) return false;
        return step.x == 0 || step.y == 0 || open(toX, fromY) || open(fromX, toY);
    };
    int count = 1;
    pathX[0] = (unsigned char)x;
    pathY[0] = (unsigned char)y;
    sides[0] = side;
    while (count <= Length) {
        Step step = Along(facing, side);
        if (!passes(x, y, step)) {
            const Step wanted = step;
            float least = 1000.0f;
            for (const int turn : { -1, 1, -2, 2 }) {
                const Step other = Turned(wanted, turn);
                const float apart = Apart(AngleOf((float)other.x, (float)other.y), facing);
                if (apart > 75.0f || !passes(x, y, other)) continue;
                const float cost = apart + (passes(x + other.x, y + other.y, wanted) ? 0.0f : 50.0f);
                if (cost < least - 0.01f) { least = cost; step = other; }
            }
            if (least == 1000.0f) break;
            side = 0.0f;
        }
        x += step.x;
        y += step.y;
        pathX[count] = (unsigned char)x;
        pathY[count] = (unsigned char)y;
        sides[count] = side;
        ++count;
    }
    return count;
}
}
