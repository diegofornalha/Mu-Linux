#pragma once
// DirectWalk.h — caminar hacia un lado de la pantalla, sin destino.
//
// DESVIACION: el 0.97k sólo camina hasta la casilla que se clickea.  El teclado,
// el mando y el joystick táctil caminan mientras se sostiene una dirección: son
// tramos cortos que se renuevan en marcha, con el mismo paquete que un click al
// piso.  Al soltar, el héroe termina en la casilla a la que está entrando.

namespace DirectWalk
{
// Una vez por tick de input, después del andador (Player_ProcessInput).  (x, y)
// es la dirección en la pantalla, con la y hacia abajo; (0, 0) si no se pide
// ninguna.  pressed: en este tick se apretó una (le gana a la orden en curso).
void Tick(unsigned char* hero, float x, float y, bool pressed);

// Se está pidiendo una dirección: el click al piso y los skills esperan.
bool Wanted();

// La acción de un jugador (OBJECT::CurrentAction) es un golpe o un skill.
bool IsAttack(unsigned char action);

// Recién se mandó un tramo: el click al piso, el ataque y levantar un item esperan.
// Con sólo mouse, nunca.
bool JustSent();

// Cuánto tiene que pasar entre un 0x10 y el siguiente, en ms, para que al server le
// lleguen separados aunque la red sea irregular (net/MovePacer.h).
DWORD MoveGap();

// Las casillas cruzan de un lado al otro la recta hacia donde se camina
// (WalkDirection::Along).  El andador (MovePath) lleva al héroe por la recta y no de
// centro en centro: corre (x, y), el centro de la casilla `point` de su camino.  Al
// server le llegan las mismas casillas, y donde para es siempre el centro de una.
void OntoLine(int point, float& x, float& y);

// Cuánto está el héroe a un costado de la recta, en unidades del mundo (al lado de una
// pared va por el centro de las casillas): la primera persona no se balancea.
void Drift(float& x, float& y);

// El server contestó un 0x10 del héroe: (x, y) es la última casilla del camino.
void Confirmed(int x, int y);
}
