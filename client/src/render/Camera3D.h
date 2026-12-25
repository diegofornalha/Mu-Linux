#pragma once
// Camera3D.h — cámara del juego: las vistas, girarla e inclinarla.
//
// DESVIACION: vistas (CameraView.h).  El 0.97k tiene la cámara fija.  Z pasa a la
// siguiente (normal, cerca, primera persona y lejos) y la rueda acerca o aleja de a
// poco; se guarda en Config.ini.  La primera persona (FirstPerson.h) parte de la de
// afuera y al salir vuelve a donde estaba.
//
// DESVIACION (DLL Camera3D.cpp + Controller.cpp): la cámara gira alrededor del héroe y
// se inclina.  El DLL lo hacía de a 6 grados, con F10 y arrastrando con el botón del
// medio.  Acá giran las flechas, arrastrar con ese botón, o el mouse solo después de
// la X, que retiene el cursor como en primera persona.  No se guarda: vuelve al
// ángulo de siempre al llegar a la vista normal con Z o desde Opciones, o con F11.
//
// El giro es CameraAngle[2], como en el original: de ahí sale hacia dónde se camina.
//
// DESVIACION: en la vista de lejos la Q la suelta del héroe para pasear (CameraTour.h).

#include "render/CameraView.h"

class CCamera3D {
public:
    // Se ve el horizonte: inclinada hacia él, o en primera persona.  Llevan cielo, niebla
    // de distancia y el recorte amplio.
    bool ShowsHorizon() const;
    // Cuánto (CameraView::Horizon), sin contar la primera persona: en el cuadro que se
    // dibuja, y en el último paso.  Y el alcance, sin la opción que lo agranda.
    float HorizonWeight() const;
    float StepHorizon() const { return m_Horizon; }
    float HorizonRange() const { return CameraView::HorizonRange(m_Zoom); }

    // Vista elegida (CameraView::View); con la rueda, la más parecida.
    int  GetView();
    void SetView(int view);
    void NextView();                    // tecla Z, con aviso en pantalla
    bool FirstPersonChosen();           // nunca con la interfaz táctil
    // Sólo la anota: llega en el aviso del navegador, con el juego en pausa, y ahí no se
    // puede guardar Config.ini (abrir un archivo también lo pausa).  La atiende StepView.
    void WheelView(int notches);

    // Grados hacia la derecha y hacia abajo.  Lo que mueve el mouse se ve en el cuadro
    // siguiente; las teclas giran eso en cada paso, repartido entre sus cuadros.
    struct Turn { float right = 0.0f, below = 0.0f; };
    void TurnByMouse(Turn turn);
    void TurnByKeys(Turn turn) { m_Keys = turn; }
    // Tecla X: el mouse gira la cámara, o vuelve a ser el cursor.
    void ToggleMouse();
    bool MouseTurns();                  // fuera de la primera persona; de paseo, siempre
    void StopMouse() { m_MouseTurns = false; }
    // Botón del medio.
    void BeginDrag(int x, int y);
    void Drag(int x, int y);
    void EndDrag() { m_Dragging = false; }
    void Restore();                     // F11
    void LeaveMap();
    // El paseo la gira y la acerca sin guardarlo, y al terminar queda como estaba: de a
    // poco, o de golpe.
    void BeginTour();
    void EndTour(bool atOnce);
    // El CameraAngle[2] que vale para caminar: volviendo a un ángulo, ése.
    float ControlYaw() const;

    // Un paso de la transición y del giro, y lo que se suma a la cámara.  Lo llama
    // MoveMainCamera, una vez por paso de simulación, y con eso Place la ubica.
    CameraView::Offset StepView();
    void Place(const CameraView::Offset& view) const;
    // Al dibujar, después de interpolar: con lo último que se movió el mouse.
    void ApplyTurn() const;
    // Lo que le falta (o le sobra) a la del paso para ser la del cuadro que se dibuja.
    Turn FrameTurn() const;

private:
    void LoadView();
    void SaveView() const;
    void StepTurn();
    void StepRise();
    void Add(Turn turn);
    void ReturnTo(float yaw, float tilt);
    float RiseAt(float zoom, float tilt) const;
    CameraView::Offset OffsetAt(float zoom, float tilt) const;

    float m_Zoom     = 0.0f;    // el de ahora; 0: todavía no se leyó Config.ini
    float m_ZoomGoal = 0.0f;
    float m_ZoomBefore = 0.0f;  // en el paso anterior
    int   m_Notches = 0;        // de la rueda, todavía sin atender
    bool  m_ZoomByWheel = false;
    bool  m_First    = false;   // primera persona; m_Zoom sigue siendo el de afuera
    float m_TourZoom = 0.0f;    // de paseo, el m_ZoomGoal que había; si no, 0

    float m_Yaw  = 0.0f;        // el CameraAngle[2] del paso
    float m_Tilt = 0.0f;        // CameraView::Tilted
    Turn  m_Keys;               // para el paso que viene
    Turn  m_Mouse;              // desde el último paso
    Turn  m_Step;               // lo que giraron las teclas, o la vuelta, en ese paso
    bool  m_Moved     = false;  // en ese paso giró
    bool  m_Returning = false;  // va hacia un ángulo: el de siempre, o el de antes del paseo
    float m_GoalYaw = 0.0f, m_GoalTilt = 0.0f;
    // Lo que la levanta el terreno en el paseo, y hasta que se acomoda al volver.
    bool  m_RisesSlowly = false;
    float m_RiseBefore = 0.0f, m_Rise = 0.0f;
    float m_HorizonBefore = 0.0f, m_Horizon = 0.0f;
    bool  m_MouseTurns = false;
    bool  m_Dragging = false;
    int   m_CursorX  = 0;
    int   m_CursorY  = 0;
};

extern CCamera3D gCamera3D;
