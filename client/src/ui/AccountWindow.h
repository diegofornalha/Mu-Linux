#pragma once

// DESVIACION 0.97.55: cuenta y contraseña secundaria desde el cliente.
//
// En el login, los botones que el panel del 0.97k trae dibujados y sin uso
// abren una ventana para crear una cuenta, recuperar la contraseña o
// cambiarla.  Al crear la cuenta se elige la protección: ninguna, una
// contraseña secundaria o una app autenticadora (se muestra el QR).
//
// DESVIACION: en este server la protección no se ofrece (OffersSecondary, en
// AccountWindow.cpp).  La cuenta se crea sin ella, cambiar la contraseña no la
// pide, y quien se la olvidó tiene que hablar con el administrador.
//
// Dentro del juego, la primera acción protegida de la sesión (borrar un
// personaje, el baúl, comerciar, vender, tirar ítems, el guild) hace que el
// server pida la secundaria: la misma ventana, con un solo campo.
namespace AccountWindow {

bool IsOpen();
void Close();

// Al desconectar.
void Reset();

// --- Pantalla de login ---
// Etiquetas y resaltado de los tres botones nuevos del panel de la cuenta.
void RenderLoginButtons(int dialogY);
// Clicks sobre esos botones y sobre la ventana.  true si la ventana está
// abierta: el login no debe mirar ni el mouse ni el Enter de ese cuadro.
bool UpdateLogin(int dialogY, bool connected);

// --- Dentro del juego ---
void UpdateMouse();
bool Contains(int x, int y);
// El rectángulo del cuadro, si está abierto: tapa a los ítems 3D de los paneles.
bool Area(int& x, int& y, int& width, int& height);

// La ventana tiene el foco del teclado: las letras no van a los atajos.
bool HasTextFocus();
// Una tecla de texto.  true si la tomó la ventana.
bool OnChar(int character);

void Render();

// Respuestas del server: F1:10 (alta, cambio, recuperación) y F3:C0 (pedido
// de la secundaria en el juego).
void OnAccountResult(const unsigned char* msg, int size);
void OnSecurityState(const unsigned char* msg, int size);

} // namespace AccountWindow
