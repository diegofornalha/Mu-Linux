#pragma once
// CameraView.h — cuentas de las vistas de la cámara (cerca, normal, lejos y primera
// persona) y de cuánto se la inclina.  Sin nada del juego: las prueba tests/CameraView.py.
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

// Cuánto mira hacia abajo cada distancia sin inclinarla, en grados desde el horizonte.
// La normal, 41.5; al acercarse se mira más de frente, y al alejarse más desde arriba,
// para que el borde de lo que manda el server no entre en cuadro.
inline float Down(float zoom) { return 41.5f + (zoom - 1.0f) * 12.2222f; }

// tilt: lo que la inclina el jugador, en grados que se suman a Down (negativos: más
// hacia el horizonte).  Los topes son de la suma: ni al ras del suelo ni desde el techo.
constexpr float MinDown = 12.0f, MaxDown = 75.0f;
inline float Tilted(float zoom, float tilt)
{
    const float down = Down(zoom);
    return down + tilt < MinDown ? MinDown - down : down + tilt > MaxDown ? MaxDown - down : tilt;
}

// El punto que queda en el centro de la pantalla, contado desde los pies del héroe.  Al
// acercarse sube al pecho, y también al mirar hacia el horizonte: si no, el héroe
// taparía lo que tiene adelante.
inline float Aim(float zoom, float tilt)
{
    const float aim = -34.7f + (zoom < 1.0f ? (1.0f - zoom) * 190.0f : 0.0f);
    return tilt < 0.0f ? aim - tilt * 4.0f : aim;
}

// Lo que se suma a la cámara del 0.97k: hacia atrás, hacia arriba y la inclinación
// en grados (positiva: más hacia abajo).
struct Offset { float back, up, pitch; };

// La normal mira 41.5 grados hacia abajo desde 1000 atrás y 850 arriba del héroe:
// el eje de la lente toca, a 1335 de distancia, un punto 35 por debajo de sus pies.
// Inclinarla la mueve en un arco alrededor de ese punto (Aim).  En la normal, sin
// inclinar, todo da 0 exacto: es la cámara de siempre, bit por bit.
inline Offset At(float zoom, float tilt = 0.0f)
{
    if (zoom == 1.0f && tilt == 0.0f) return { 0.0f, 0.0f, 0.0f };
    struct Place { float back, up, down; };
    const auto place = [](float z, float t) {
        const float down = Down(z) + t;
        const float distance = 1335.2f * z, aim = Aim(z, t);
        return Place{ distance * std::cos(down * 0.017453292f), aim + distance * std::sin(down * 0.017453292f), down };
    };
    const Place here = place(zoom, tilt), normal = place(1.0f, 0.0f);
    return { here.back - normal.back, here.up - normal.up, here.down - normal.down };
}

// La misma, `more` más arriba y mirando al mismo punto: para que no la tape el terreno.
inline Offset Raised(Offset view, float zoom, float tilt, float more)
{
    view.up += more;
    view.pitch = std::atan2(850.0f + view.up - Aim(zoom, tilt), 1000.0f + view.back) * 57.29578f - 41.5f;
    return view;
}

// Cuánto se ve del horizonte (0..1) mirando `down` grados hacia abajo.  Sin inclinar, el
// borde de arriba de la pantalla da en el suelo; al bajar la cámara pasa el alcance de
// lo que se dibuja, y a los 6 grados ya van enteras la niebla que lo tapa y el cielo.
inline float Horizon(float zoom, float down)
{
    const float seen = (Down(zoom) - down) / 6.0f;
    return seen < 0.0f ? 0.0f : seen > 1.0f ? 1.0f : seen;
}

// Alcance con el horizonte a la vista: la niebla se cierra (al 85 %, Camera_FogEnd) 42
// casillas más allá del héroe, y hasta la mitad no hay (Camera_FogStart): 16 casillas en la
// vista de lejos, 21 en la de cerca.  Desde los ojos, zoom 0.
constexpr float SeenBeyond = 4200.0f;
inline float HorizonRange(float zoom) { return (1335.2f * zoom + SeenBeyond) / 0.85f; }
}
