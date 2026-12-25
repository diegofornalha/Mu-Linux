#pragma once
#include <cstdint>
#include <string>
namespace Platform {
enum class InputEventType { MouseMove, LeftDown, LeftUp, LeftDoubleClick, RightDown, RightUp, Wheel, MiddleDown, MiddleUp, ImeStart, ImeEnd, Text };
struct InputEvent { InputEventType type; int x = 0; int y = 0; int wheel = 0; uint32_t character = 0; };
struct ImeState { uint32_t conversion = 0; uint32_t sentence = 0; };
// Segunda poción desde el mando (RB).  No es una letra: con el teclado, la W
// camina y la R también repara.
constexpr int PadPotionKey = 0x88;
// Mando (gamepad) o joystick táctil.  move: palanca en pantalla, -1..1 (y hacia
// abajo).  attack / skill: botones sostenidos (golpe básico / skill elegido).
// selectSkill: ranura de skill a dejar elegida (-1 = ninguna).  cycleSkill: +1 /
// -1 = pasar al skill siguiente / anterior.  Los dos valen por una lectura.
struct PadState {
    float moveX = 0; float moveY = 0; bool attack = false; bool skill = false;
    int selectSkill = -1; int cycleSkill = 0;
};
class IInput {
public:
    virtual ~IInput() = default;
    // Códigos lógicos heredados 0..255; conserva bits alto/bajo y consumo por consulta.
    virtual bool HasImeModeIndicator() const = 0;
    virtual int16_t KeyState(int key) = 0;
    virtual void CaptureMouse(bool capture) = 0;
    virtual ImeState ReadImeState(bool clearActive = false) = 0;
    virtual void PositionIme(int x, int y, int width, int height) = 0;
    // Texto del portapapeles en UTF-8 (vacío si no hay texto). Lo usa Ctrl+V.
    virtual std::string ClipboardText() = 0;
    // Estado del mando; sin mando, todo en cero.
    virtual PadState Pad() { return {}; }
    // Opción de controles: en clásico el mando no se lee (ver eControlMode).
    virtual void SetGamepadEnabled(bool) {}
    // Mirar con el mouse (primera persona): el puntero se esconde y queda retenido en
    // la ventana, y lo que se mueve no llega como MouseMove.  En el navegador puede
    // negarse, y el jugador lo suelta con Esc: HasMouseLook dice si lo tiene.
    virtual void SetMouseLook(bool) {}
    virtual bool HasMouseLook() { return false; }
    // Lo que se movió desde la última lectura, en píxeles.  false: nada.
    virtual bool TakeMouseLook(float&, float&) { return false; }
    // Palanca derecha del mando, -1..1.  Con wanted gira la vista en vez de mover el
    // cursor.
    virtual void LookStick(bool, float& x, float& y) { x = y = 0; }
};
IInput& GetInput();
} // namespace Platform
