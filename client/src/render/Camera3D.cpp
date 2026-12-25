#include "stdafx.h"
#include "render/Camera3D.h"
#include "render/CameraTour.h"
#include "render/FirstPerson.h"
#include "render/FirstPersonLook.h"
#include "app/config/UserSettings.h"
#include "app/core/Window.h"
#include "assets/text/ClientText.h"
#include "game/core/RenderInterpolation.h"
#include "platform/Text.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"

using FirstPersonLook::Blend;
using FirstPersonLook::Shortest;

CCamera3D gCamera3D;

namespace {
    const float kDefaultYaw = -45.0f;   // Game_CharSelectTick
    const float kOverGround = 120.0f;   // lo que queda entre la cámara y el terreno

    // El camino de vuelta en un paso: frena al llegar, y no va tan rápido que maree.
    float Back(float left)
    {
        const float part = left * 0.25f;
        return part > 12.0f ? 12.0f : part < -12.0f ? -12.0f : part;
    }

    // Tocando la tecla varias veces, el aviso nuevo reemplaza al anterior: no se apilan.
    void Announce(const char* text)
    {
        static char s_shown[96] = "";
        if (DAT_07e11d9c > 0 && DAT_07e11d9c <= 6 && strcmp(&Notice[264 * (DAT_07e11d9c - 1)], s_shown) == 0) --DAT_07e11d9c;
        Platform::TextCopySecure(s_shown, text);
        UI_AddNotice(s_shown, 1);
    }

    // Cuánto hay que levantar la cámara para que no quede dentro de una ladera, ni la
    // ladera entre ella y el punto que mira.  Donde se camina el terreno es casi llano:
    // sólo pasa junto a un borde alto, como los de la arena de duelos.
    float Hidden(const float* hero, float yaw, const CameraView::Offset& view, float aim)
    {
        const auto inMap = [](float at) { return at < 0.0f ? 0.0f : at > 25500.0f ? 25500.0f : at; };
        const float angle = yaw * 0.017453292f, back = 1000.0f + view.back, height = 850.0f + view.up;
        float more = 0.0f;
        for (float part = 0.25f; part <= 1.0f; part += 0.25f) {
            const float ground = RequestTerrainHeight(inMap(hero[0] - sinf(angle) * back * part),
                                                      inMap(hero[1] - cosf(angle) * back * part)) - hero[2];
            const float need = aim + (ground - aim) / part + kOverGround - height;
            if (need > more) more = need;
        }
        return more;
    }
}

bool CCamera3D::ShowsHorizon() const { return m_HorizonBefore > 0.0f || m_Horizon > 0.0f || FirstPerson::Showing(); }

float CCamera3D::HorizonWeight() const { return Blend(m_HorizonBefore, m_Horizon, RenderInterpolation_Alpha()); }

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
    return FirstPersonChosen() ? CameraView::First : CameraView::Nearest(m_TourZoom > 0.0f ? m_TourZoom : m_ZoomGoal);
}

void CCamera3D::SetView(int view)
{
    if (view < 0 || view >= CameraView::Count) return;
    LoadView();
    CameraTour::Stop();
    m_First = view == CameraView::First;
    if (!m_First) m_ZoomGoal = CameraView::Zooms[view];
    // La normal es también la salida para el que giró y se perdió.
    if (view == CameraView::Normal) ReturnTo(kDefaultYaw, 0.0f);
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
    Announce(text);
}

void CCamera3D::WheelView(int notches)
{
    if (SceneFlag == 5) m_Notches += notches;
}

void CCamera3D::Restore()
{
    if (SceneFlag != 5) return;
    SetView(CameraView::Normal);
    Announce(gClientText.Get(ClientTextId::CameraRestored));
}

void CCamera3D::BeginTour()
{
    LoadView();
    if (m_ZoomByWheel) SaveView();
    m_ZoomByWheel = false;
    m_TourZoom = m_ZoomGoal;
    // Yendo hacia un ángulo, el que vale es ése.
    if (!m_Returning) { m_GoalYaw = CameraAngle[2]; m_GoalTilt = m_Tilt; }
    m_Returning = false;
    if (!m_RisesSlowly) m_Rise = RiseAt(m_Zoom, m_Tilt);
}

void CCamera3D::EndTour(bool atOnce)
{
    if (m_TourZoom == 0.0f) return;
    m_ZoomGoal = m_TourZoom;
    m_TourZoom = 0.0f;
    // Lo último del mouse ya se vio: si quedara para el paso, cortaría la vuelta.
    Add(m_Mouse);
    m_Mouse = m_Keys = {};
    ReturnTo(m_GoalYaw, m_GoalTilt);
    if (!atOnce) return;
    m_Zoom = m_ZoomGoal;
    CameraAngle[2] = m_GoalYaw;
    m_Tilt = m_GoalTilt;
    m_RisesSlowly = false;
}

void CCamera3D::ReturnTo(float yaw, float tilt)
{
    m_GoalYaw = yaw;
    m_GoalTilt = tilt;
    m_Returning = true;
}

float CCamera3D::ControlYaw() const { return m_Returning ? m_GoalYaw : CameraAngle[2]; }

void CCamera3D::LeaveMap()
{
    CameraTour::LeaveMap();
    if (m_TourZoom > 0.0f) m_Zoom = m_ZoomGoal = m_TourZoom;
    m_TourZoom = 0.0f;
    m_RisesSlowly = false;
    // CameraAngle[2] lo repone el que entra al mapa (Game_CharSelectTick).
    m_Tilt = m_HorizonBefore = m_Horizon = 0.0f;
    m_Keys = m_Mouse = m_Step = {};
    m_Moved = m_Returning = m_MouseTurns = m_Dragging = false;
}

void CCamera3D::ToggleMouse()
{
    if (SceneFlag != 5 || gWindow.IsTouchHud()) return;
    if (FirstPersonChosen() || CameraTour::Active()) { FirstPerson::ToggleMouse(); return; }
    m_MouseTurns = !m_MouseTurns;
    Announce(gClientText.Get(m_MouseTurns ? ClientTextId::MouseTurnsOn : ClientTextId::MouseTurnsOff));
}

bool CCamera3D::MouseTurns()
{
    return (m_MouseTurns || CameraTour::Active()) && SceneFlag == 5 && !gWindow.IsTouchHud() && !FirstPersonChosen();
}

void CCamera3D::TurnByMouse(Turn turn)
{
    m_Mouse.right += turn.right;
    m_Mouse.below += turn.below;
}

void CCamera3D::BeginDrag(int x, int y)
{
    if (SceneFlag != 5 || FirstPersonChosen()) return;
    m_Dragging = true;
    m_CursorX = x;
    m_CursorY = y;
}

void CCamera3D::Drag(int x, int y)
{
    if (!m_Dragging || SceneFlag != 5 || gWindow.GetHeight() == 0) return;
    const float degrees = FirstPersonLook::MouseDegrees(gUserSettings.GetLookSpeed()) * 480.0f / (float)gWindow.GetHeight();
    TurnByMouse({ (x - m_CursorX) * degrees, (y - m_CursorY) * degrees });
    m_CursorX = x;
    m_CursorY = y;
}

void CCamera3D::Add(Turn turn)
{
    if (turn.right != 0.0f) CameraAngle[2] = Shortest(0.0f, CameraAngle[2] + turn.right);
    m_Tilt = CameraView::Tilted(m_Zoom, m_Tilt + turn.below);
}

void CCamera3D::StepTurn()
{
    const float yaw = CameraAngle[2], tilt = m_Tilt;
    if (m_Mouse.right != 0.0f || m_Mouse.below != 0.0f || m_Keys.right != 0.0f || m_Keys.below != 0.0f) m_Returning = false;
    // Lo del mouse ya se vio.
    Add(m_Mouse);
    const float drawnYaw = CameraAngle[2], drawnTilt = m_Tilt;
    if (m_Returning) {
        const float right = Shortest(CameraAngle[2], m_GoalYaw), below = m_GoalTilt - m_Tilt;
        if (fabsf(right) < 0.2f && fabsf(below) < 0.2f) {
            CameraAngle[2] = m_GoalYaw;
            m_Tilt = m_GoalTilt;
            m_Returning = false;
        } else {
            Add({ Back(right), Back(below) });
        }
    } else {
        Add(m_Keys);
    }
    m_Mouse = m_Keys = {};
    m_Step = { Shortest(drawnYaw, CameraAngle[2]), m_Tilt - drawnTilt };
    m_Moved = CameraAngle[2] != yaw || m_Tilt != tilt;
    m_Yaw = CameraAngle[2];
}

// Cuánto la levanta el terreno.  Sin inclinarla mira desde lo alto y no hace falta.
float CCamera3D::RiseAt(float zoom, float tilt) const
{
    if (tilt >= 0.0f) return 0.0f;
    return Hidden(CameraTour::Focus(), CameraAngle[2], CameraView::At(zoom, tilt), CameraView::Aim(zoom, tilt));
}

// Siguiendo al héroe vale lo de cada cuadro.  El paseo cruza lomas: sube rápido, para no
// meterse adentro, y baja de a poco; al volver, hasta llegar a lo que toca.
void CCamera3D::StepRise()
{
    m_RisesSlowly = m_RisesSlowly || CameraTour::Showing();
    if (!m_RisesSlowly) return;
    const float need = RiseAt(m_Zoom, CameraView::Tilted(m_Zoom, m_Tilt));
    m_RiseBefore = m_Rise;
    m_Rise += (need - m_Rise) * (need > m_Rise ? 0.5f : 0.12f);
    if (!CameraTour::Showing() && fabsf(need - m_Rise) < 0.5f) m_RisesSlowly = false;
}

// Lo que se suma a la cámara girada en CameraAngle[2].
CameraView::Offset CCamera3D::OffsetAt(float zoom, float tilt) const
{
    tilt = CameraView::Tilted(zoom, tilt);
    const CameraView::Offset view = CameraView::At(zoom, tilt);
    const float more = m_RisesSlowly ? Blend(m_RiseBefore, m_Rise, RenderInterpolation_Alpha()) : RiseAt(zoom, tilt);
    return more > 0.0f ? CameraView::Raised(view, zoom, tilt, more) : view;
}

CameraView::Offset CCamera3D::StepView()
{
    LoadView();
    if (m_Notches != 0) {
        if (!FirstPersonChosen()) {
            m_ZoomGoal = CameraView::Wheel(m_ZoomGoal, m_Notches);
            m_ZoomByWheel = !CameraTour::Active();
        } else if (m_Notches < 0) {
            SetView(CameraView::Near);   // hacia atrás, sale a la de cerca
        }
        m_Notches = 0;
    }
    m_ZoomBefore = m_Zoom;
    if (m_Zoom != m_ZoomGoal) {
        m_Zoom += (m_ZoomGoal - m_Zoom) * 0.25f;
        if (m_ZoomGoal - m_Zoom < 0.002f && m_Zoom - m_ZoomGoal < 0.002f) {
            m_Zoom = m_ZoomGoal;
            // La rueda se guarda al llegar, no en cada muesca.
            if (m_ZoomByWheel) SaveView();
            m_ZoomByWheel = false;
        }
    }
    StepTurn();
    CameraTour::Step(m_Zoom);
    StepRise();
    const CameraView::Offset view = OffsetAt(m_Zoom, m_Tilt);
    m_HorizonBefore = m_Horizon;
    m_Horizon = m_Tilt < 0.0f ? CameraView::Horizon(m_Zoom, 41.5f + view.pitch) : 0.0f;
    return view;
}

// La cuenta del original (MoveMainCamera), alrededor de donde se ve al héroe, o de donde
// va el paseo.
void CCamera3D::Place(const CameraView::Offset& view) const
{
    const float* hero = CameraTour::Focus();
    float in[3] = { 0.0f, -1000.0f - view.back, 0.0f }, turn[3] = { 0.0f, 0.0f, CameraAngle[2] }, out[3], matrix[3][4];
    AngleMatrix(turn, matrix);
    VectorIRotate(in, matrix, out);
    CameraPosition[0] = out[0] + hero[0];
    CameraPosition[1] = out[1] + hero[1];
    CameraPosition[2] = hero[2] + 1000.0f - 150.0f + view.up;
    CameraAngle[0] = EarthQuake - 48.5f + view.pitch;
}

CCamera3D::Turn CCamera3D::FrameTurn() const
{
    const float rest = 1.0f - RenderInterpolation_Alpha();
    return { m_Mouse.right - m_Step.right * rest, m_Mouse.below - m_Step.below * rest };
}

void CCamera3D::ApplyTurn() const
{
    // Quieta, vale la interpolada.
    if (!Hero || CameraTopViewEnabled || (!m_Moved && m_Mouse.right == 0.0f && m_Mouse.below == 0.0f)) return;
    const float alpha = RenderInterpolation_Alpha();
    const Turn turn = FrameTurn();
    CameraAngle[2] = m_Yaw + turn.right;
    Place(OffsetAt(Blend(m_ZoomBefore, m_Zoom, alpha), m_Tilt + turn.below));
}
