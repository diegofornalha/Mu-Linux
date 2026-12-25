#pragma once
// Camera3D.h — cámara del juego: vistas y cámara orbital.
//
// DESVIACION (DLL Camera3D.cpp + Controller.cpp): el 0.97k tiene la cámara
// fija.  F10 activa la cámara 3D y F11 la vuelve a la posición inicial; con
// ella activa, arrastrar con el botón del medio la gira (horizontal) y la
// inclina (vertical), y la rueda cambia el FOV.  MoveMainCamera toma de acá
// el FOV, la inclinación, la altura y el alcance.
//
// DESVIACION: vistas (CameraView.h).  Z pasa a la siguiente (normal, cerca, primera
// persona y lejos) y la rueda acerca o aleja de a poco; se guarda en Config.ini.  Se
// suman a la cámara de arriba, esté o no girada.  La primera persona (FirstPerson.h)
// parte de ella y al salir vuelve a donde estaba.

#include "render/CameraView.h"

class CCamera3D {
public:
    bool IsEnabled() const { return m_Enabled; }
    // Se ve el horizonte: con F10 girada o en primera persona.  Llevan cielo, niebla
    // de distancia y el recorte amplio.
    bool ShowsHorizon() const;
    void Toggle();
    void Restore();

    void BeginDrag(int x, int y);
    void EndDrag() { m_Dragging = false; }
    void Drag(int x, int y);
    // true si la rueda se usó para el zoom (y no tiene que llegar al chat).
    bool Wheel(int delta);

    float GetFov() const { return m_Fov; }
    float GetPitch() const { return m_Pitch; }
    float GetHeight() const { return m_Height; }
    // Alcance del plano lejano; crece al alejar la cámara del suelo.
    float GetViewFar() const;

    // Vista elegida (CameraView::View); con la rueda, la más parecida.
    int  GetView();
    void SetView(int view);
    void NextView();                    // tecla Z, con aviso en pantalla
    bool FirstPersonChosen();           // nunca con la interfaz táctil
    // Sólo la anota: llega en el aviso del navegador, con el juego en pausa, y ahí no se
    // puede guardar Config.ini (abrir un archivo también lo pausa).  La atiende StepView.
    void WheelView(int notches);
    // Un paso de la transición y lo que se suma a la cámara.  Lo llama
    // MoveMainCamera, una vez por paso de simulación.
    CameraView::Offset StepView();

private:
    void LoadView();
    void SaveView() const;

    bool  m_Enabled  = false;
    bool  m_Dragging = false;
    int   m_CursorX  = 0;
    int   m_CursorY  = 0;
    float m_Fov      = 50.0f;   // DLL: SetFloat(0x00524CC1, 50.0f)
    float m_Pitch    = 48.5f;   // binario: 0x00552D54
    float m_Height   = 150.0f;  // binario: 0x0055297C
    float m_Zoom     = 0.0f;    // el de ahora; 0: todavía no se leyó Config.ini
    float m_ZoomGoal = 0.0f;
    int   m_Notches = 0;        // de la rueda, todavía sin atender
    bool  m_ZoomByWheel = false;
    bool  m_First    = false;   // primera persona; m_Zoom sigue siendo el de afuera
};

extern CCamera3D gCamera3D;
