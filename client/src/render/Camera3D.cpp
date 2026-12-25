#include "stdafx.h"
#include "render/Camera3D.h"
#include "render/FirstPerson.h"
#include "app/config/UserSettings.h"
#include "assets/text/ClientText.h"
#include "platform/Text.h"
#include "globals.h"
#include "functions.h"

CCamera3D gCamera3D;

namespace {
    const float kDefaultFov    = 50.0f;
    const float kDefaultPitch  = 48.5f;
    const float kDefaultHeight = 150.0f;
    const float kDefaultYaw    = -45.0f;   // Game_CharSelectTick
}

bool CCamera3D::ShowsHorizon() const { return m_Enabled || FirstPerson::Showing(); }

void CCamera3D::Toggle()
{
    if (SceneFlag != 5) return;
    m_Enabled = !m_Enabled;
    m_Dragging = false;
    // En primera persona no se la vería: sale a la de siempre.
    if (FirstPersonChosen()) SetView(CameraView::Nearest(m_ZoomGoal));
    UI_AddNotice((char*)gClientText.Get(m_Enabled ? ClientTextId::Camera3DOn : ClientTextId::Camera3DOff), 1);
}

void CCamera3D::Restore()
{
    if (SceneFlag != 5) return;
    m_Fov = kDefaultFov;
    m_Pitch = kDefaultPitch;
    m_Height = kDefaultHeight;
    CameraAngle[2] = kDefaultYaw;
    SetView(CameraView::Normal);
    UI_AddNotice((char*)gClientText.Get(ClientTextId::CameraRestored), 1);
}

void CCamera3D::BeginDrag(int x, int y)
{
    if (!m_Enabled || SceneFlag != 5 || FirstPersonChosen()) return;
    m_Dragging = true;
    m_CursorX = x;
    m_CursorY = y;
}

// Pasos y topes del DLL: 6 grados de giro por evento, 2.42 de inclinación y
// 44 de altura, inclinación entre 22.5 y 90.
void CCamera3D::Drag(int x, int y)
{
    if (!m_Enabled || !m_Dragging || SceneFlag != 5) return;
    if (x > m_CursorX) CameraAngle[2] += 6.0f;
    if (x < m_CursorX) CameraAngle[2] -= 6.0f;
    if (CameraAngle[2] > 315.0f || CameraAngle[2] < -405.0f) CameraAngle[2] = kDefaultYaw;
    if (y > m_CursorY && m_Pitch > 22.5f) { m_Pitch -= 2.42f; m_Height -= 44.0f; }
    if (y < m_CursorY && m_Pitch < 90.0f) { m_Pitch += 2.42f; m_Height += 44.0f; }
    m_CursorX = x;
    m_CursorY = y;
}

// Rueda hacia atrás aleja (más FOV), hacia adelante acerca; entre el 50 % y
// el 200 % del valor inicial, de a 2 grados.
bool CCamera3D::Wheel(int delta)
{
    if (!m_Enabled || m_Dragging || SceneFlag != 5 || delta == 0 || FirstPersonChosen()) return false;
    if (delta < 0 && m_Fov <= kDefaultFov * 2.0f) m_Fov += 2.0f;
    if (delta > 0 && m_Fov >= kDefaultFov * 0.5f) m_Fov -= 2.0f;
    return true;
}

float CCamera3D::GetViewFar() const
{
    const float lift = m_Height - kDefaultHeight;
    // DESVIACION: al alejar con la rueda (más FOV) también crece el alcance.
    const float zoom = m_Fov > kDefaultFov ? m_Fov / kDefaultFov : 1.0f;
    return (3000.0f + (lift < 0.0f ? -lift : lift) * 3.0f) * zoom;
}

// Config.ini guarda la vista y la distancia (en primera persona, la que había).  Si no
// se corresponden, la vista la cambió la página o el launcher: manda ella.
void CCamera3D::LoadView()
{
    if (m_ZoomGoal > 0.0f) return;
    const int view = gUserSettings.GetCameraView();
    const float zoom = gUserSettings.GetCameraZoom() / 100.0f;
    m_First = view == CameraView::First;
    m_Zoom = m_ZoomGoal = m_First || CameraView::Nearest(zoom) == view ? zoom : CameraView::Zooms[view];
}

void CCamera3D::SaveView() const
{
    gUserSettings.SetCamera(m_First ? CameraView::First : CameraView::Nearest(m_ZoomGoal),
                            (int)(m_ZoomGoal * 100.0f + 0.5f));
}

bool CCamera3D::FirstPersonChosen()
{
    LoadView();
    return m_First && !gWindow.IsTouchHud();
}

int CCamera3D::GetView()
{
    return FirstPersonChosen() ? CameraView::First : CameraView::Nearest(m_ZoomGoal);
}

void CCamera3D::SetView(int view)
{
    if (view < 0 || view >= CameraView::Count) return;
    LoadView();
    m_First = view == CameraView::First;
    if (!m_First) m_ZoomGoal = CameraView::Zooms[view];
    SaveView();
}

void CCamera3D::NextView()
{
    static const ClientTextId names[CameraView::Count] = {
        ClientTextId::ViewNormal, ClientTextId::ViewNear, ClientTextId::ViewFar, ClientTextId::ViewFirst };
    if (SceneFlag != 5) return;
    const int view = CameraView::Next(GetView(), !gWindow.IsTouchHud());
    SetView(view);
    char text[96];
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::CameraView), gClientText.Get(names[view]));
    // Pasando por varias, el aviso nuevo reemplaza al anterior: no se apilan.
    static char s_shown[sizeof(text)] = "";
    if (DAT_07e11d9c > 0 && DAT_07e11d9c <= 6 && strcmp(&Notice[264 * (DAT_07e11d9c - 1)], s_shown) == 0) --DAT_07e11d9c;
    strcpy(s_shown, text);
    UI_AddNotice(text, 1);
}

void CCamera3D::WheelView(int notches)
{
    if (SceneFlag == 5) m_Notches += notches;
}

CameraView::Offset CCamera3D::StepView()
{
    LoadView();
    if (m_Notches != 0) {
        if (!FirstPersonChosen()) {
            m_ZoomGoal = CameraView::Wheel(m_ZoomGoal, m_Notches);
            m_ZoomByWheel = true;
        } else if (m_Notches < 0) {
            SetView(CameraView::Near);   // hacia atrás, sale a la de cerca
        }
        m_Notches = 0;
    }
    if (m_Zoom != m_ZoomGoal) {
        m_Zoom += (m_ZoomGoal - m_Zoom) * 0.25f;
        if (m_ZoomGoal - m_Zoom < 0.002f && m_Zoom - m_ZoomGoal < 0.002f) {
            m_Zoom = m_ZoomGoal;
            // La rueda se guarda al llegar, no en cada muesca.
            if (m_ZoomByWheel) SaveView();
            m_ZoomByWheel = false;
        }
    }
    return CameraView::At(m_Zoom);
}
