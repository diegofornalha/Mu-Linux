#pragma once
// KeyboardControls.h — caminar y atacar con el teclado.
//
// DESVIACION: el 0.97k camina y ataca sólo con el mouse.  Con [Input] WalkMode
// en "mouse y teclado" o "sólo teclado" (Opciones > Visión y teclado), WASD y las
// flechas caminan hacia ese lado de la pantalla, F golpea y T lanza el skill
// elegido al monstruo más cercano mientras se sostienen.  Como la W camina, la
// segunda poción de la barra pasa a la R.
//
// En primera persona (FirstPerson.h) las flechas de los costados giran la vista, y
// el click al piso no camina: errarle a un monstruo no mueve al héroe.
//
// En la interfaz táctil no vale: los botones de la página mandan esas teclas.

namespace KeyboardControls
{
bool Enabled();
// "Sólo teclado", o en primera persona: el click al piso no camina (los monstruos,
// los NPC y los items se siguen clickeando).
bool GroundClickWalks();

struct State
{
    float moveX = 0, moveY = 0;          // dirección en la pantalla, y hacia abajo
    bool  pressed = false;               // en esta lectura se apretó una dirección
    bool  attack = false, skill = false;
};
// Una vez por tick de input.  blocked: hay un texto, un diálogo o un menú que se
// queda con el teclado.
State Read(bool blocked);

// Una sola vez, a poco de entrar al mapa: tres líneas en el chat con lo nuevo (el
// que tocaba la W por costumbre se encuentra con que el héroe camina).
void Notice();

// Tecla de cada poción de la barra: 0 y 2 son Q y E; la 1, W o R.
int PotionKey(int slot);
// Ctrl con esa tecla sobre un item lo deja en la ranura.  En el navegador también
// vale Shift: fuera de pantalla completa Ctrl+W cierra la pestaña.
bool AssigningPotion();
}
