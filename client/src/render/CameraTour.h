#pragma once
// CameraTour.h — el paseo: el héroe se queda y la cámara recorre el mapa.
//
// DESVIACION: la cámara del 0.97k no se separa del héroe.  En la vista de lejos
// (Camera3D.h) la Q la suelta: WASD o la palanca la llevan por el mapa, con Shift más
// rápido, y el mouse, las flechas y la rueda la giran y la acercan.  Otra Q, o cambiar de
// vista, la devuelve al héroe como estaba.  También vuelve sola si lo atacan, si muere o
// si cambia de mapa.
//
// La Q sigue siendo la primera poción de la barra mientras haga falta: peleando, o con la
// vida a medio llenar.
//
// El server manda lo que hay a 15 casillas del héroe: más lejos sólo se ve el lugar.  En
// la interfaz táctil no está, porque sus botones mandan esa tecla, y en el laberinto
// tampoco: ahí el mapa se esconde a propósito.

namespace CameraTour
{
bool Active();
// Paseando, o volviendo al héroe.
bool Showing();
// Lo que sigue la cámara: la posición del héroe, o la del paseo.  Al dibujar, la del cuadro.
const float* Focus();

// La Q es ahora para empezarlo o para volver, y no para tomar la poción.
bool TakesKey();
void Toggle();
void Stop();
// Doble click en el mapa: la lleva a esa casilla.
void GoTo(int x, int y);

// Una vez por tick de input.  (x, y): hacia dónde se la lleva en la pantalla, con la y
// hacia abajo.
void TickInput(float x, float y);
// Un paso de la cámara (CCamera3D::StepView).  zoom: de cerca va más despacio.
void Step(float zoom);
void LeaveMap();

// Mientras vive, el héroe está donde mira la cámara: para el clima, los bichos y los
// sonidos, que nacen o se oyen alrededor de él.
class Surroundings
{
public:
    Surroundings();
    ~Surroundings();
    Surroundings(const Surroundings&) = delete;
    Surroundings& operator=(const Surroundings&) = delete;

private:
    bool  m_Moved;
    float m_Hero[3] = {};
};
}
