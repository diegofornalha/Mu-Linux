#pragma once
// CameraView.h — cuentas de las vistas de la cámara (cerca, normal, lejos y primera
// persona).  Sin nada del juego: las prueba tests/CameraView.py.
#include <cmath>

namespace CameraView
{
// En el orden de [Camera] View (UserOptionTable::kCameraView).
enum View { Normal = 0, Near, Far, First, Count };

// La distancia de cada vista, en veces la normal, y hasta dónde llega la rueda.  La
// primera persona (FirstPerson.h) no tiene: al salir se vuelve a la que había.
constexpr float Zooms[First] = { 1.0f, 0.55f, 1.45f };
constexpr float MinZoom = 0.4f, MaxZoom = 1.7f;

// La vista a la que se parece más una distancia elegida con la rueda.
inline int Nearest(float zoom)
{
    int best = Normal;
    for (int view = Near; view < First; ++view)
        if (std::fabs(zoom - Zooms[view]) < std::fabs(zoom - Zooms[best])) best = view;
    return best;
}

// Cada toque de Z acerca un paso, y después de la más cercana va la más lejana.
inline int Next(int view, bool first)
{
    return view == Normal ? Near : view == Near ? (first ? First : Far) : view == First ? Far : Normal;
}

// La rueda, en muescas (positivas: acercar).  Se detiene en la normal, para que se
// pueda volver a ella sin buscarla.
inline float Wheel(float zoom, int notches)
{
    zoom *= std::pow(0.92f, (float)notches);
    if (std::fabs(zoom - 1.0f) < 0.04f) return 1.0f;
    return zoom < MinZoom ? MinZoom : zoom > MaxZoom ? MaxZoom : zoom;
}

// Lo que se suma a la cámara del 0.97k: hacia atrás, hacia arriba y la inclinación
// en grados (positiva: más hacia abajo).
struct Offset { float back, up, pitch; };

// La normal mira 41.5 grados hacia abajo desde 1000 atrás y 850 arriba del héroe:
// el eje de la lente toca, a 1335 de distancia, un punto 35 por debajo de sus pies.
// Al acercarse se mira más de frente y ese punto sube al pecho; al alejarse se mira
// más desde arriba, para que el borde de lo que manda el server no entre en cuadro.
// En la normal todo da 0 exacto: es la cámara de siempre, bit por bit.
inline Offset At(float zoom)
{
    if (zoom == 1.0f) return { 0.0f, 0.0f, 0.0f };
    struct Place { float back, up, down; };
    const auto place = [](float z) {
        const float down = 41.5f + (z - 1.0f) * 12.2222f;
        const float distance = 1335.2f * z, aim = -34.7f + (z < 1.0f ? (1.0f - z) * 190.0f : 0.0f);
        return Place{ distance * std::cos(down * 0.017453292f), aim + distance * std::sin(down * 0.017453292f), down };
    };
    const Place here = place(zoom), normal = place(1.0f);
    return { here.back - normal.back, here.up - normal.up, here.down - normal.down };
}
}
