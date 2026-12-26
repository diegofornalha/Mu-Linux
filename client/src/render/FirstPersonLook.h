#pragma once
// FirstPersonLook.h — cuentas de la primera persona.  Sin nada del juego: las
// prueba tests/FirstPerson.py.
#include <cmath>

namespace FirstPersonLook
{
// Los ojos, sobre el piso que pisa el héroe; montado, más arriba.
constexpr float EyeHeight = 150.0f, MountedEyeHeight = 200.0f;
// De los ojos de un jugador a la punta de la cabeza.
constexpr float AboveEyes = 20.0f;
constexpr float Fov = 60.0f;
// Cuánto se puede mirar hacia abajo (negativo: hacia arriba), en grados.
constexpr float MinDown = -60.0f, MaxDown = 75.0f, StartDown = 8.0f;
// Pasos de 40 ms que tarda la cámara en llegar a los ojos o en volver.
constexpr int Steps = 10;
// Desde qué parte del recorrido está dentro del cuerpo.
constexpr float InsideBody = 0.86f;
// Qué parte de lo que le falta para alcanzar al héroe recorre la vista en cada paso.
constexpr float FollowAlong = 0.4f, FollowUp = 0.3f;
// Un brillo más cerca que esto tapa la vista.
constexpr float NearestGlow = 70.0f;
// Tope de la luz de un efecto según a cuánto está su centro de los ojos.  Los skills en
// área rodean al héroe con anillos de luz pensados para verse de arriba: desde adentro
// dejarían la pantalla en blanco.  leaves: el que nace en el héroe y se va, como el
// tornado del Twister; pegado a los ojos es una pared, y aparece al alejarse.
inline float LightLimit(float distance, bool leaves)
{
    const float shown = distance < 60.0f ? 0.0f : (distance - 60.0f) * 0.01f;
    const float around = distance <= 150.0f ? 0.3f : distance < 300.0f ? 0.3f + (distance - 150.0f) * 0.018f : 1000.0f;
    return leaves && shown < around ? shown : around;
}
// Cuánto le queda de luz a un brillo (un cuadrado que siempre mira a la cámara) de ese
// ancho a esa distancia: de arriba ninguno pasa de un tercio del alto de la pantalla, y
// pegado a los ojos la llenaría.  Al que brilla de más (peak; el anillo del Blast, cuatro
// veces) le queda menos.
inline float GlowLeft(float distance, float size, float peak)
{
    if (distance >= size * 2.5f) return 1.0f;
    const float left = (distance - size * 0.4f) / (size * 2.1f);
    if (left <= 0.0f) return 0.0f;
    const float limit = 1.0f / (1.0f - left);
    return peak > limit ? left * limit / peak : left;
}
// Y a cada brillo de los que forman un rayo: visto de punta se suman todos en el mismo
// lugar.  dx, dy, dz: de los ojos a un punto del rayo; x, y, z: hacia dónde va.
inline float BeamLeft(float dx, float dy, float dz, float x, float y, float z)
{
    const float both = (dx * dx + dy * dy + dz * dz) * (x * x + y * y + z * z);
    if (both <= 0.0f) return 1.0f;
    const float dot = dx * x + dy * y + dz * z, along = dot * dot / both;
    return 1.0f - 0.65f * along * along;
}

// CameraAngle[0]: 0 mira derecho hacia abajo y -90 al horizonte.
inline float Pitch(float down) { return down - 90.0f; }

// De un ángulo a otro por el lado corto, -180..180.
inline float Shortest(float from, float to)
{
    const float d = std::fmod(to - from, 360.0f);
    return d > 180.0f ? d - 360.0f : d < -180.0f ? d + 360.0f : d;
}
inline float Blend(float from, float to, float t) { return from + (to - from) * t; }
inline float BlendAngle(float from, float to, float t) { return from + Shortest(from, to) * t; }
// Arranca y frena de a poco.
inline float Ease(float t) { return t * t * (3.0f - 2.0f * t); }

// yaw: como CameraAngle[2]; al crecer se gira hacia la derecha.
struct Look { float yaw = 0.0f, down = 0.0f; };

inline Look Turned(Look look, float right, float below)
{
    look.yaw = Shortest(0.0f, look.yaw + right);
    look.down += below;
    if (look.down < MinDown) look.down = MinDown;
    if (look.down > MaxDown) look.down = MaxDown;
    return look;
}

// CameraAngle[2] de quien mira hacia `facing` (OBJECT::Angle[2]), y al revés.
inline float YawFacing(float facing) { return Shortest(0.0f, 180.0f - facing); }

// Grados que gira la vista por cada unidad que se mueve el mouse (la pantalla mide
// 480 de alto), y por segundo con las flechas o la palanca.  speed: 1..9.
inline float MouseDegrees(int speed) { return 0.04f * speed; }
inline float KeyDegrees(int speed) { return 24.0f * speed; }

// Cuánto conviene atacar a un monstruo que está a (dx, dy) casillas: menos es mejor,
// y negativo no es candidato.  Manda el que está adelante; de los que quedan a los
// costados o atrás, sólo los que ya están encima.
inline float TargetCost(float dx, float dy, float yaw)
{
    const float distance = std::sqrt(dx * dx + dy * dy);
    if (distance < 0.5f) return distance;
    const float ahead = yaw * 0.017453292f;
    const float dot = (dx * std::sin(ahead) + dy * std::cos(ahead)) / distance;
    const float apart = std::acos(dot > 1.0f ? 1.0f : dot < -1.0f ? -1.0f : dot) * 57.29578f;
    if (apart <= 60.0f) return distance * (1.0f + apart / 20.0f);
    return distance <= 3.0f ? 1000.0f + distance : -1.0f;
}
}
