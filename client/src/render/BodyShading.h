#pragma once
// DESVIACION: cuánta luz recibe cada lado de un modelo, con s = dot(sol, normal):
//   luz = max(s * pendiente + base, s * pendiente del piso + piso)
// El original (IDA 0x004404E0) deja en 20 % todo lo que no mira al sol. Con la
// cámara de siempre esos lados casi no se ven; desde que gira (CameraView.h) se los
// mira de frente, y las caras y las paredes quedaban casi negras. En el mapa el piso
// sube y tiene su propia pendiente, así la forma se sigue notando: de costado al sol,
// 82 %; de espaldas, 44 %. Lo que mira al sol queda idéntico, con su brillo.
// La elección de personaje, el login y los modelos de las ventanas (inventario,
// tiendas) conservan la luz del original.
namespace BodyShading {
// Pendiente, base, piso y pendiente del piso.
inline constexpr float Original[4]={0.8f,0.4f,0.2f,0.0f};
inline constexpr float World[4]={0.8f,0.4f,0.82f,0.16f};
// La fija Render_Scene3D mientras dibuja el mapa.
inline bool world=false;
inline const float* Coefficients() { return world?World:Original; }
}
