#pragma once
// FirstPerson.h — la vista desde los ojos del héroe.
//
// DESVIACION: el 0.97k se ve siempre desde arriba.  Con [Camera] View = 3 (la Z o
// Opciones > Visión y teclado) la cámara se mete en la cabeza del héroe y el mouse
// gira la vista: el navegador esconde y retiene el puntero, y para el juego el
// cursor queda clavado en el centro del cuadro, donde se dibuja la mira.  Así todo
// lo que se elige con el cursor (monstruos, NPC, items, objetos) sigue igual.
//
// Una ventana, un diálogo o el chat devuelven el cursor hasta que se cierran.  Si lo
// suelta el jugador (X, Esc, cambiar de pestaña), vuelve a mirar con la X o un click.
//
// El mouse también se retiene para girar la cámara de afuera (la X, Camera3D.h), con la
// mira más arriba que el héroe.  Ahí, soltarlo es dejar de girar con él.  En el paseo
// (CameraTour.h) se suelta y se vuelve a tomar como acá, y no hay mira.
//
// En la interfaz táctil no está: Z pasa de cerca a lejos.

struct CHARACTER;

namespace FirstPerson
{
// La cámara está en los ojos, o yendo o volviendo.
bool Showing();
// Está dentro del cuerpo: el héroe no se dibuja (ni su montura ni sus brillos).
bool Inside();
// Un brillo suyo, o pegado a los ojos: taparía toda la vista.
bool HidesGlow(const void* owner, const float* position);
// Lo más que puede brillar un efecto con el centro ahí (FirstPersonLook.h): 0, no se ve.
float LightLimit(const float* position, bool leaves);
// Un brillo grande (del ancho `size`) pierde luz al acercarse a los ojos.  Devuelve la
// que hay que usar: la misma, o una copia que vale hasta la próxima llamada.
float* DimGlow(float* light, const float* position, float size);
// Cuánto les queda a los de un rayo que sale de `from` y avanza de a `step`: visto de
// punta, como el del héroe, se suman todos.
float BeamLeft(const float* from, const float* step);
// El mouse mira: MouseX/MouseY están en la mira.
bool Aiming();
// La caja con que el mouse elige a un jugador (OBJECT::OBB) llega al pecho: alcanza mirando
// desde arriba, pero por los ojos el click de cerca le pasa por encima del hombro.  Ahí la
// sube hasta la cabeza.
void RaiseBox(const CHARACTER* player, float* box);
// Cuánto de la cámara es la de los ojos, 0..1, en el cuadro que se dibuja.
float Weight();
// El CameraAngle[2] que vale para caminar y apuntar.  Yendo o volviendo de los ojos,
// el de llegada: si no, el héroe doblaría con la cámara.
float ControlYaw();

// Un paso de simulación, alrededor de la cuenta de la cámara de siempre
// (MoveMainCamera): Begin le devuelve su giro y End la lleva a los ojos.
void BeginStep();
void EndStep();

// Al dibujar, después de interpolar: la cámara gira con lo último que se movió el
// mouse, y no cada 40 ms.
void ApplyLook();

// Una vez por tick de input, antes de todo: toma o suelta el mouse, y con él deja
// el cursor en la mira; y lee las flechas, que giran la cámara en cualquier vista.
// uiOpen: hay algo abierto que se maneja con el cursor.  keysBlocked: algo se queda
// con el teclado.  También fuera del mapa, para soltarlo.
void TickInput(bool uiOpen, bool keysBlocked);

// Tecla X en primera persona o de paseo: suelta el mouse, o lo vuelve a tomar.
void ToggleMouse();
// Click en el mundo con el mouse suelto: vuelve a mirar.  true: era para eso, el
// juego no lo ve.
bool TakesClick();
// El mouse está suelto y un click lo vuelve a tomar: para avisarlo en pantalla.
bool WaitsClick();

// Dónde queda la mira, en la pantalla de 640 x 480.
void Crosshair(int& x, int& y);

// El daño que recibe el héroe sale de su cabeza: lo lleva adelante de la cámara.
// Devuelve false si el punto no es suyo.
bool PlaceOwnNumber(float* position);
}
