#pragma once
// DESVIACION: lo que sólo va cerca del héroe cuando se ve el horizonte.  El terreno y los
// objetos del mapa llegan hasta donde se cierra la niebla; el pasto, hasta el radio de detalle,
// y el mouse sólo busca el suelo hasta PickRange.  Lo fija MoveMainCamera en cada paso.
#include <cmath>
namespace DrawDistance {
inline constexpr float DetailRange = 3500.0f, PickRange = 3500.0f;
inline float heroX = 0.0f, heroY = 0.0f, detailRange = 0.0f;   // 0 = sin límite
inline void Set(float x, float y, float range) { heroX = x; heroY = y; detailRange = range; }
inline float FromHero(float x, float y) {
    const float dx = x - heroX, dy = y - heroY;
    return std::sqrt(dx * dx + dy * dy);
}
// true si el mouse busca el suelo en el punto del mundo (x, y).
inline bool Pickable(float x, float y) { return detailRange <= 0.0f || FromHero(x, y) <= PickRange; }
// Cuánto del alto del pasto va en (x, y), 0..1: se acorta en el último cuarto del radio, para
// que no termine en una línea.
inline float Grass(float x, float y) {
    if (detailRange <= 0.0f) return 1.0f;
    const float rest = (detailRange - FromHero(x, y)) / (detailRange * 0.25f);
    return rest < 0.0f ? 0.0f : rest > 1.0f ? 1.0f : rest;
}
}
