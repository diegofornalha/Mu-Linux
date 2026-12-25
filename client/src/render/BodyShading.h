#pragma once
// DESVIACION: cuánta luz recibe cada lado de un modelo:
//   luz = max(dot(sol, normal) * pendiente + base, piso)
// El original (IDA 0x004404E0) deja en 20 % todo lo que no mira al sol. Con la
// cámara de siempre esos lados casi no se ven; desde que gira (CameraView.h) se los
// mira de frente, y las caras y las paredes quedaban casi negras. En el mapa la luz
// envuelve al modelo: lo que mira al sol sigue igual y lo demás se distingue.
// La elección de personaje, el login y los modelos de las ventanas (inventario,
// tiendas) conservan la luz del original.
namespace BodyShading {
inline constexpr float Original[3]={0.8f,0.4f,0.2f};
inline constexpr float World[3]={0.16f,0.82f,0.5f};
// La fija Render_Scene3D mientras dibuja el mapa.
inline bool world=false;
inline const float* Coefficients() { return world?World:Original; }
}
