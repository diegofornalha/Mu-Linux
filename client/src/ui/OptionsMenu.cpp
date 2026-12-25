#include "stdafx.h"
#include "render/BufferedDraw.h"
#include "platform/Text.h"
#include <climits>
#include "ui/OptionsMenu.h"
#include "app/config/UserSettings.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "assets/text/ClientText.h"
#include "net/HWID.h"
#include "audio/SoundManager.h"
#include "platform/Web/WebPage.h"
#include "platform/IWindow.h"
#include "assets/data/ContentCatalog.h"
#include "render/Camera3D.h"

COptionsMenu gOptionsMenu;

namespace {
// DLL OptionsMenu.cpp: cajas de 120x22 centradas, separadas 7, desde y=60.
// DESVIACION: 200 de ancho. Las opciones propias tienen textos más largos que las
// del DLL y no entraban en la caja, o quedaban debajo de las flechas.
struct OptionsLayout {
    static constexpr int Width = 200, X = (640 - Width) / 2, Y = 60, Height = 22, Gap = 7;
    static constexpr int Step = Height + Gap;
    static constexpr int BarLabelWidth = Width / 3;           // "Sonido:"
    static constexpr int BarX = X + BarLabelWidth;
    static constexpr int BarWidth = Width - BarLabelWidth - 8;
    static constexpr int BarHeight = 8, BarY = (Height - BarHeight) / 2;
    static constexpr int Levels = 9;                          // CSound: 1..9 (0 = mudo)
};
using Layout = OptionsLayout;

const char* const LanguageNames[MAX_USER_LANGUAGE] = { "English", "Espa\xC3\xB1" "ol", "Portugu\xC3\xAA" "s" };

int RowY(int row) { return Layout::Y + row * Layout::Step; }

bool Inside(int x, int y, int width, int height)
{
    return MouseX >= (DWORD)x && MouseX < (DWORD)(x + width) && MouseY >= (DWORD)y && MouseY < (DWORD)(y + height);
}

// DLL Util.cpp CenterTextPosY: alto del texto en el espacio de 480.
int CenterTextY(const char* text, int centerY)
{
    SIZE size = {};
    gFont.MeasureText(gFont.GetTextDC(), text, Platform::TextLength(text), &size);
    return centerY - ((480 * size.cy / (int)gWindow.GetHeight()) >> 1);
}

void FillTriangle(float x, float y, float width, float height)
{
    const float left = (float)Screen_ToGLX(x), right = (float)Screen_ToGLX(x + width);
    const float top = (float)gWindow.GetHeight() - (float)Screen_ToGLY(y);
    const float bottom = (float)gWindow.GetHeight() - (float)Screen_ToGLY(y + height);
    BufferedDraw::Begin(BufferedDraw::Primitive::Triangles);
    BufferedDraw::Vertex2f(left, top);
    BufferedDraw::Vertex2f(left, bottom);
    BufferedDraw::Vertex2f(right, (top + bottom) / 2.0f);
    BufferedDraw::End();
}

void OpenDialogData()
{
    char path[MAX_PATH];
    Dialog_LoadBMD(LocalizedDataPath("Data/Local/Dialog", ".bmd", path, sizeof(path)));
}
}

// IDA: RenderErrorMessage (0x0051AF50) arranca con DisableAlphaBlend; el DLL
// engancha ahí (0x0051AF65) para volver a la lista cuando no hay cartel.
void COptionsMenu::OnErrorMessageFrame()
{
    if (!ErrorMessage) m_Page = PAGE_MAIN;   // ErrorMessage
}

bool COptionsMenu::Clicked(int x, int y, int width, int height) const
{
    return Inside(x, y, width, height) && MouseLButton && MouseLButtonPush;
}

void COptionsMenu::ConsumeClick() const
{
    MouseLButtonPush = 0;
    MouseUpdateTime = 0;   // MouseUpdateTime
    MouseUpdateTimeMax = 6;   // MouseUpdateTimeMax
    PlayBuffer(25, 0, 0);
}

// DLL RenderBox: bitmap 240 (Message_box) y, con el mouse encima, otra pasada
// aditiva en (0.8, 0.6, 0.4).  Los títulos usan ese color sin hover.
void COptionsMenu::RenderBox(float x, float y, float width, float height, bool title) const
{
    GL_ResetState();
    if (title) BufferedDraw::Color3f(0.8f, 0.6f, 0.4f); else BufferedDraw::Color3f(1.0f, 1.0f, 1.0f);
    GL_DrawTexture(240, x, y, width, height, 0.0f, 0.0f, 213.0f / 256.0f, 1.0f, 1, 1);
    if (!title && Inside((int)x, (int)y, (int)width, (int)height)) {
        BufferedDraw::Color3f(0.8f, 0.6f, 0.4f);
        GL_SetBlendAdditive();
        GL_DrawTexture(240, x, y, width, height, 0.0f, 0.0f, 213.0f / 256.0f, 1.0f, 1, 1);
        GL_ResetState();
    }
    BufferedDraw::Color3f(1.0f, 1.0f, 1.0f);
}

void COptionsMenu::RenderLabel(float x, float y, float width, const char* text) const
{
    EnableAlphaTest(true);
    RenderText((int)x, CenterTextY(text, (int)y + Layout::Height / 2), const_cast<char*>(text),
               (int)(width * gWindow.GetWidth() / 640), 1, nullptr);
}

namespace {
const char* ToggleValue(bool value)
{
    const int language = gUserSettings.GetLanguage();
    if (language == USER_LANG_SPANISH) return value ? "S\xC3\xAD" : "No";
    if (language == USER_LANG_PORTUGUESE) return value ? "Ligado" : "Desligado";
    return value ? "On" : "Off";
}
}

void COptionsMenu::RenderToggle(float y, const char* label, bool value) const
{
    char text[96];
    Platform::TextFormatSecure(text, "%s: %s", label, ToggleValue(value));
    RenderButton(y, text);
}

void COptionsMenu::RenderButton(float y, const char* label, bool title) const
{
    RenderBox((float)Layout::X, y, (float)Layout::Width, (float)Layout::Height, title);
    RenderLabel((float)Layout::X, y, (float)Layout::Width, label);
}

// true si el mouse está sobre la fila; `clicked` indica si se pulsó.
bool COptionsMenu::UpdateToggle(int y, bool& clicked) const
{
    clicked = false;
    if (!Inside(Layout::X, y, Layout::Width, Layout::Height)) return false;
    if (Clicked(Layout::X, y, Layout::Width, Layout::Height)) {
        ConsumeClick();
        clicked = true;
    }
    return true;
}

void COptionsMenu::RenderLevelBar(float y, const char* label, bool enabled, int level) const
{
    RenderBox((float)Layout::X, y, (float)Layout::Width, (float)Layout::Height);
    char text[96];
    if (!enabled) {
        Platform::TextFormatSecure(text, "%s: Off", label);
        RenderLabel((float)Layout::X, y, (float)Layout::Width, text);
        return;
    }
    Platform::TextFormatSecure(text, "%s:", label);
    RenderLabel((float)Layout::X, y, (float)Layout::BarLabelWidth, text);
    // DLL RenderSoundVolume: marco gris, fondo negro y un segmento blanco por nivel.
    const float bx = (float)Layout::BarX, by = y + Layout::BarY;
    const float segment = (float)Layout::BarWidth / Layout::Levels;
    EnableAlphaTest(true);
    BufferedDraw::Color3f(0.2f, 0.2f, 0.2f);
    GL_DrawRect(bx, by, Layout::BarWidth + 2.0f, (float)Layout::BarHeight);
    BufferedDraw::Color3f(0.0f, 0.0f, 0.0f);
    GL_DrawRect(bx + 1.0f, by + 1.0f, (float)Layout::BarWidth, Layout::BarHeight - 2.0f);
    for (int i = 0; i < Layout::Levels; ++i) {
        if (i < level) BufferedDraw::Color3f(1.0f, 1.0f, 1.0f); else BufferedDraw::Color3f(0.0f, 0.0f, 0.0f);
        GL_DrawRect(bx + 1.0f + i * segment, by + 1.0f, segment, Layout::BarHeight - 2.0f);
    }
    GL_ResetState();
    BufferedDraw::Color3f(1.0f, 1.0f, 1.0f);
}

// Segmento de la barra bajo el mouse (nivel 1..9), o -1.  DESVIACION: volver a
// pulsar el primer segmento con nivel 1 deja el sonido en 0 (mudo).
int COptionsMenu::LevelBarHit(int y) const
{
    const int segment = Layout::BarWidth / Layout::Levels;
    for (int i = 0; i < Layout::Levels; ++i)
        if (Clicked(Layout::BarX + 1 + i * segment, y + Layout::BarY, segment, Layout::BarHeight))
            return i + 1;
    return -1;
}

// Caja con texto centrado y flechas a los costados (DLL RenderLanguage:
// bitmaps 0xFE/0xFF/0x100, normal/hover/apretada; la derecha va espejada).
void COptionsMenu::RenderSelector(float y, const char* text, bool canLeft, bool canRight) const
{
    RenderBox((float)Layout::X, y, (float)Layout::Width, (float)Layout::Height);
    RenderLabel((float)Layout::X, y, (float)Layout::Width, text);
    const float size = (float)Layout::Height;
    auto arrow = [&](float x, bool mirrored) {
        const int tex = !Inside((int)x, (int)y, Layout::Height, Layout::Height) ? 0xFE
                      : (MouseLButtonPush ? 0x100 : 0xFF);
        GL_DrawTexture(tex, x, y, size, size, mirrored ? 1.0f : 0.0f, 0.0f,
                       mirrored ? -1.0f : 1.0f, 1.0f, 1, 1);
    };
    if (canLeft) arrow((float)Layout::X, false);
    if (canRight) arrow((float)(Layout::X + Layout::Width - Layout::Height), true);
}

// -1 / +1 si se pulsó una flecha; 0 si el mouse está encima sin pulsar o en la
// caja; INT_MIN si está fuera.
int COptionsMenu::UpdateSelector(int y, bool canLeft, bool canRight) const
{
    const int size = Layout::Height, right = Layout::X + Layout::Width - size;
    if (canLeft && Clicked(Layout::X, y, size, size)) { ConsumeClick(); return -1; }
    if (canRight && Clicked(right, y, size, size)) { ConsumeClick(); return 1; }
    return Inside(Layout::X, y, Layout::Width, Layout::Height) ? 0 : INT_MIN;
}

void COptionsMenu::RenderLanguage(float y) const
{
    const int language = gUserSettings.GetLanguage();
    const char* name = language >= 0 ? LanguageNames[language]
                                     : gClientText.Get(ClientTextId::LanguageDefault);
    RenderSelector(y, name, language > USER_LANG_DEFAULT, language < MAX_USER_LANGUAGE - 1);
}

void COptionsMenu::RenderMusicControls(float y) const
{
    const float width = Layout::Width / 2.0f, x = Layout::X + width / 2.0f;
    RenderBox(x, y, width, (float)Layout::Height);
    const float icon = Layout::Height / 2.0f;
    const float ix = x + (width - icon) / 2.0f, iy = y + (Layout::Height - icon) / 2.0f;
    EnableAlphaTest(true);
    if (gSound.IsMusicStoppedByUser()) {
        BufferedDraw::Color3f(0.0f, 1.0f, 0.0f);
        FillTriangle(ix, iy, icon, icon);
    } else {
        BufferedDraw::Color3f(1.0f, 0.0f, 0.0f);
        GL_DrawRect(ix, iy, icon, icon);
    }
    GL_ResetState();
    BufferedDraw::Color3f(1.0f, 1.0f, 1.0f);
}

// DLL Language::ReloadLanguage: textos, diálogos y aviso al server.
void COptionsMenu::ChangeLanguage(int language)
{
    gUserSettings.SetLanguage(language);
    OpenTextData();
    OpenDialogData();
    gContentCatalog.LanguageChanged();
    // En el login puede estar conectado sólo el ConnectServer o todavía no
    // haber llegado F1/00. Recv_JoinServer enviará la selección al entrar.
    if (language != USER_LANG_DEFAULT && !gNetwork.IsConnectServerMode() && CurrentProtocolState != 0)
        Lang_Send(language);
}

void COptionsMenu::Render()
{
    const DWORD color = m_dwTextColor, back = m_dwBackColor;
    m_dwTextColor = 0xFFFFFFFFu;
    m_dwBackColor = 0;
    switch (m_Page) {
    case PAGE_GENERAL: RenderGeneral(); break;
    case PAGE_ANTILAG: RenderAntilag(); break;
    case PAGE_SCREEN: RenderScreen(); break;
    case PAGE_FONT: RenderFont(); break;
    case PAGE_VIEW: RenderView(); break;
    case PAGE_ADVANCED: RenderAdvanced(); break;
    case PAGE_GRAPHICS: RenderGraphics(); break;
    case PAGE_LIGHTING: RenderLighting(); break;
    case PAGE_ANTILAG_WORLD:
    case PAGE_ANTILAG_EFFECTS:
    case PAGE_ANTILAG_INTERFACE: RenderAntilagGroup(); break;
    default:           RenderMain(); break;
    }
    m_dwTextColor = color;
    m_dwBackColor = back;
}

bool COptionsMenu::UpdateMouse()
{
    switch (m_Page) {
    case PAGE_GENERAL: return UpdateGeneral();
    case PAGE_ANTILAG: return UpdateAntilag();
    case PAGE_SCREEN: return UpdateScreen();
    case PAGE_FONT: return UpdateFont();
    case PAGE_VIEW: return UpdateView();
    case PAGE_ADVANCED: return UpdateAdvanced();
    case PAGE_GRAPHICS: return UpdateGraphics();
    case PAGE_LIGHTING: return UpdateLighting();
    case PAGE_ANTILAG_WORLD:
    case PAGE_ANTILAG_EFFECTS:
    case PAGE_ANTILAG_INTERFACE: return UpdateAntilagGroup();
    default:           return UpdateMain();
    }
}

// ── Lista principal ─────────────────────────────────────────────────────────
// Título, una caja por página y Cerrar (GlobalText 385, 919/920/921, 388).
// DESVIACION: Antilag pasa a Pantalla > Avanzado, junto con las opciones gráficas,
// y se agrega Visión y teclado, que no tiene texto en Text.bmd.
namespace {
const char* MainPageText(int index)
{
    static const int text[] = { 919, 920, 921 };
    return index < 3 ? GlobalText[text[index]] : gClientText.Get(ClientTextId::OptionsView);
}
}

void COptionsMenu::RenderMain()
{
    int row = 0;
    RenderBox((float)Layout::X, (float)RowY(row), (float)Layout::Width, (float)Layout::Height, true);
    RenderLabel((float)Layout::X, (float)RowY(row++), (float)Layout::Width, GlobalText[385]);
    for (int page = PAGE_GENERAL; page < PAGE_COUNT; ++page) {
        RenderBox((float)Layout::X, (float)RowY(row), (float)Layout::Width, (float)Layout::Height);
        RenderLabel((float)Layout::X, (float)RowY(row++), (float)Layout::Width, MainPageText(page - PAGE_GENERAL));
    }
    RenderBox((float)Layout::X, (float)RowY(row), (float)Layout::Width, (float)Layout::Height);
    RenderLabel((float)Layout::X, (float)RowY(row), (float)Layout::Width, GlobalText[388]);
}

bool COptionsMenu::UpdateMain()
{
    int row = 1;
    for (int page = PAGE_GENERAL; page < PAGE_COUNT; ++page, ++row) {
        if (!Inside(Layout::X, RowY(row), Layout::Width, Layout::Height)) continue;
        if (Clicked(Layout::X, RowY(row), Layout::Width, Layout::Height)) {
            ConsumeClick();
            m_Page = (Page)page;
        }
        return true;
    }
    if (!Inside(Layout::X, RowY(row), Layout::Width, Layout::Height)) return false;
    if (Clicked(Layout::X, RowY(row), Layout::Width, Layout::Height)) {
        // DLL CheckClose: ErrorMessage = NextErrorMessage, como el 0.97k.
        ConsumeClick();
        m_Page = PAGE_MAIN;
        ErrorMessage = NextErrorMessage;
        NextErrorMessage = MESSAGE_NONE;
    }
    return true;
}

// ── General ─────────────────────────────────────────────────────────────────
// Idioma desde el login, ataque automático, sonido de susurros, volúmenes,
// música y Volver. La selección local no requiere una conexión al GameServer.
namespace {
bool LanguageRowVisible() { return SceneFlag == 2 || SceneFlag == 4 || SceneFlag == 5; }
// DESVIACION: modo de control.  Táctil sólo existe en el navegador (la
// interfaz la dibuja la página); un táctil guardado se ve como joystick, que es
// lo que vale fuera de ella.
int MaxControlMode() { return WebPage::IsWeb() ? CONTROL_TOUCH : CONTROL_GAMEPAD; }
int ShownControlMode()
{
    const int mode = gUserSettings.GetControlMode();
    return mode > MaxControlMode() ? CONTROL_GAMEPAD : mode;
}
}

void COptionsMenu::RenderControlMode(float y) const
{
    static const ClientTextId names[MAX_CONTROL_MODE] = {
        ClientTextId::ControlAuto, ClientTextId::ControlClassic,
        ClientTextId::ControlGamepad, ClientTextId::ControlTouch };
    const int mode = ShownControlMode();
    char text[96];
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::ControlMode), gClientText.Get(names[mode]));
    RenderSelector(y, text, mode > CONTROL_AUTO, mode < MaxControlMode());
}

void COptionsMenu::RenderGeneral()
{
    int row = 0;
    RenderBox((float)Layout::X, (float)RowY(row), (float)Layout::Width, (float)Layout::Height, true);
    RenderLabel((float)Layout::X, (float)RowY(row++), (float)Layout::Width, GlobalText[919]);
    if (LanguageRowVisible()) RenderLanguage((float)RowY(row++));
    RenderToggle((float)RowY(row++), GlobalText[936], gUserSettings.GetPvPWithoutControl());
    RenderToggle((float)RowY(row++), gClientText.Get(ClientTextId::MountAsPet), gUserSettings.GetMountAsPet());
    RenderControlMode((float)RowY(row++));
    RenderToggle((float)RowY(row++), GlobalText[386], m_bAutoAttack != 0);
    RenderToggle((float)RowY(row++), GlobalText[387], m_bWhisperSound != 0);
    RenderLevelBar((float)RowY(row++), GlobalText[922], g_EnableSound != 0, gSound.GetSoundLevel());
    RenderLevelBar((float)RowY(row++), GlobalText[923], gSound.GetMusicEnabled() != 0, gSound.GetMusicLevel());
    if (gSound.GetMusicEnabled()) RenderMusicControls((float)RowY(row++));
    RenderBox((float)Layout::X, (float)RowY(row), (float)Layout::Width, (float)Layout::Height);
    RenderLabel((float)Layout::X, (float)RowY(row), (float)Layout::Width, GlobalText[925]);
}

bool COptionsMenu::UpdateGeneral()
{
    int row = 1;
    const int width = Layout::Width, height = Layout::Height, x = Layout::X;
    if (LanguageRowVisible()) {
        const int language = gUserSettings.GetLanguage();
        const int step = UpdateSelector(RowY(row++), language > USER_LANG_DEFAULT,
                                        language < MAX_USER_LANGUAGE - 1);
        if (step != INT_MIN) {
            if (step) ChangeLanguage(language + step);
            return true;
        }
    }
    bool clicked;
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) gUserSettings.SetPvPWithoutControl(!gUserSettings.GetPvPWithoutControl());
        return true;
    }
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) gUserSettings.SetMountAsPet(!gUserSettings.GetMountAsPet());
        return true;
    }
    {
        const int mode = ShownControlMode();
        const int step = UpdateSelector(RowY(row++), mode > CONTROL_AUTO, mode < MaxControlMode());
        if (step != INT_MIN) {
            if (step) gUserSettings.SetControlMode(mode + (step > 0 ? 1 : -1));
            return true;
        }
    }
    int y = RowY(row++);
    if (Inside(x, y, width, height)) {
        if (Clicked(x, y, width, height)) { ConsumeClick(); m_bAutoAttack ^= 1; }
        return true;
    }
    y = RowY(row++);
    if (Inside(x, y, width, height)) {
        if (Clicked(x, y, width, height)) { ConsumeClick(); m_bWhisperSound ^= 1; }
        return true;
    }
    y = RowY(row++);
    if (g_EnableSound) {
        const int level = LevelBarHit(y);
        if (level > 0) {
            ConsumeClick();
            const int value = (level == 1 && gSound.GetSoundLevel() == 1) ? 0 : level;
            gSound.SetLevels(value, gSound.GetMusicLevel());
            gUserSettings.SetSoundLevel(value);
            return true;
        }
    }
    y = RowY(row++);
    if (gSound.GetMusicEnabled()) {
        const int level = LevelBarHit(y);
        if (level > 0) {
            ConsumeClick();
            const int value = (level == 1 && gSound.GetMusicLevel() == 1) ? 0 : level;
            gSound.SetLevels(gSound.GetSoundLevel(), value);
            gUserSettings.SetMusicLevel(value);
            return true;
        }
        y = RowY(row++);
        const int cx = x + width / 4;
        if (Inside(cx, y, width / 2, height)) {
            if (Clicked(cx, y, width / 2, height)) {
                ConsumeClick();
                gSound.SetMusicStoppedByUser(!gSound.IsMusicStoppedByUser());
            }
            return true;
        }
    }
    y = RowY(row);
    if (Inside(x, y, width, height)) {
        if (Clicked(x, y, width, height)) { ConsumeClick(); m_Page = PAGE_MAIN; }
        return true;
    }
    return false;
}

// ── Antilag ─────────────────────────────────────────────────────────────────
// DESVIACION: el DLL apila una caja por opción.  Con las dos propias (clima y
// brillo) se agrupan en submenús por lo que ocultan.
namespace {
struct AntilagGroup {
    ClientTextId title;
    eAntilag options[5];
    int count;
};
const AntilagGroup AntilagGroups[] = {
    { ClientTextId::AntilagWorld,
      { ANTILAG_SHADOWS, ANTILAG_OBJECTS, ANTILAG_FLOOR, ANTILAG_WEATHER }, 4 },
    { ClientTextId::AntilagEffects,
      { ANTILAG_SKILLS, ANTILAG_STATIC_EFFECTS, ANTILAG_DYNAMIC_EFFECTS, ANTILAG_GLOW,
        ANTILAG_WINGS }, 5 },
    { ClientTextId::AntilagInterface,
      { ANTILAG_INTERFACE, ANTILAG_HEALTH_BAR }, 2 },
};
constexpr int AntilagGroupCount = sizeof(AntilagGroups) / sizeof(AntilagGroups[0]);

// Las del DLL tienen texto en Text.bmd (927-935); clima y brillo son propias.
const char* AntilagLabel(int option)
{
    if (option == ANTILAG_WEATHER) return gClientText.Get(ClientTextId::AntilagWeather);
    if (option == ANTILAG_GLOW) return gClientText.Get(ClientTextId::AntilagGlow);
    return GlobalText[927 + option];
}
}

void COptionsMenu::RenderAntilag()
{
    int row = 0;
    RenderButton((float)RowY(row++), GlobalText[926], true);
    char text[96];
    for (const auto& group : AntilagGroups) {
        Platform::TextFormatSecure(text, "%s >", gClientText.Get(group.title));
        RenderButton((float)RowY(row++), text);
    }
    RenderButton((float)RowY(row), GlobalText[925]);
}

bool COptionsMenu::UpdateAntilag()
{
    int row = 1;
    bool clicked;
    for (int i = 0; i < AntilagGroupCount; ++i) {
        if (!UpdateToggle(RowY(row++), clicked)) continue;
        if (clicked) m_Page = (Page)(PAGE_ANTILAG_WORLD + i);
        return true;
    }
    if (!UpdateToggle(RowY(row), clicked)) return false;
    if (clicked) m_Page = PAGE_ADVANCED;
    return true;
}

void COptionsMenu::RenderAntilagGroup()
{
    const AntilagGroup& group = AntilagGroups[m_Page - PAGE_ANTILAG_WORLD];
    int row = 0;
    RenderButton((float)RowY(row++), gClientText.Get(group.title), true);
    for (int i = 0; i < group.count; ++i)
        RenderToggle((float)RowY(row++), AntilagLabel(group.options[i]),
                     gUserSettings.GetAntilag(group.options[i]));
    RenderButton((float)RowY(row), GlobalText[925]);
}

bool COptionsMenu::UpdateAntilagGroup()
{
    const AntilagGroup& group = AntilagGroups[m_Page - PAGE_ANTILAG_WORLD];
    int row = 1;
    bool clicked;
    for (int i = 0; i < group.count; ++i) {
        if (!UpdateToggle(RowY(row++), clicked)) continue;
        if (clicked) gUserSettings.SetAntilag(group.options[i], !gUserSettings.GetAntilag(group.options[i]));
        return true;
    }
    if (!UpdateToggle(RowY(row), clicked)) return false;
    if (clicked) m_Page = PAGE_ANTILAG;   // Volver: a la página de Antilag
    return true;
}

// ── Pantalla ────────────────────────────────────────────────────────────────
// Modo (ventana / pantalla completa), sin bordes (sólo en ventana) y la
// resolución.  DESVIACION: el DLL lista una caja por resolución; acá es un
// selector con flechas sobre la misma tabla (CUserSettings).
namespace {
void ApplyScreen(bool windowMode, bool borderless, int resolution)
{
#ifdef __EMSCRIPTEN__
    // Navegador: la pantalla completa es de la página y la resolución es la
    // de dibujo; el tamaño final lo calcula WebPage::Size con la proporción
    // de la página.  No hay bordes que sacar.
    if (windowMode == WebPage::IsFullscreen()) WebPage::SetFullscreen(!windowMode);
    gUserSettings.SetWindow(true, false, resolution);
    DWORD webWidth, webHeight;
    WebPage::Size(webWidth, webHeight);
    gWindow.ChangeMode(gWindow.IsWindowMode(), false, webWidth, webHeight);
    return;
#endif
    DWORD width = gWindow.GetRealWidth(), height = gWindow.GetHeight();
    CUserSettings::GetResolutionSize(resolution, &width, &height);
    gWindow.ChangeMode(windowMode, borderless, width, height);
    gUserSettings.SetWindow(windowMode, borderless, resolution);
}
int CurrentResolution()
{
#ifdef __EMSCRIPTEN__
    // El tamaño real sigue la proporción de la página y casi nunca está en la
    // tabla: vale la elegida.
    return gUserSettings.GetResolution();
#else
    return CUserSettings::FindResolution(gWindow.GetRealWidth(), gWindow.GetHeight());
#endif
}
// DESVIACION: sólo las resoluciones que el monitor tiene como modo de
// pantalla; las demás se saltean con las flechas.
bool SupportedResolution(int index)
{
    DWORD width = 0, height = 0;
    return CUserSettings::GetResolutionSize(index, &width, &height) &&
           Platform::GetWindow().SupportsResolution(width, height);
}
// La siguiente resolución soportada en esa dirección, o -1.  Desde una fuera
// de la tabla (-1), hacia adelante es la primera.
int NextResolution(int from, int direction)
{
    for (int i = from + direction; i >= 0 && i < MAX_USER_RESOLUTION; i += direction)
        if (SupportedResolution(i)) return i;
    return -1;
}
// Sin bordes no existe en el navegador.
bool ShowBorderless()
{
#ifdef __EMSCRIPTEN__
    return false;
#else
    return gWindow.IsWindowMode();
#endif
}
}

namespace {
// Orden por FPS; 0 representa sin límite. Un valor personalizado del INI se
// conserva al abrir y las flechas eligen su vecino sin normalizarlo en secreto.
const int RenderLimits[]={25,30,60,120,144,0};
int AdjacentRenderLimit(int current, int direction) {
    if (direction>0) {
        if (!current) return 0;
        for (int value:RenderLimits) if (value>current) return value;
        return 0;
    }
    if (!current) return 144;
    for (int i=4;i>=0;--i) if (RenderLimits[i]<current) return RenderLimits[i];
    return current;
}
}
void COptionsMenu::RenderScreen()
{
    int row = 0;
    RenderButton((float)RowY(row++), GlobalText[920], true);
    RenderButton((float)RowY(row++), gClientText.Get(gWindow.IsWindowMode()
        ? ClientTextId::ScreenWindowed : ClientTextId::ScreenFullscreen));
    if (ShowBorderless())
        RenderToggle((float)RowY(row++), gClientText.Get(ClientTextId::ScreenBorderless),
                     gWindow.IsBorderless());
    char text[32];
    Platform::TextFormatSecure(text, "%lu x %lu", (unsigned long)gWindow.GetRealWidth(), (unsigned long)gWindow.GetHeight());
    const int resolution = CurrentResolution();
    RenderSelector((float)RowY(row++), text, resolution > 0 && NextResolution(resolution, -1) >= 0,
                   NextResolution(resolution, 1) >= 0);
    // DESVIACION: controles de presentación dentro del panel Pantalla existente.
    RenderToggle((float)RowY(row++),gClientText.Get(ClientTextId::RenderVSync),gUserSettings.GetVSync());
    if (m_VSyncUnavailable) RenderButton((float)RowY(row++),gClientText.Get(ClientTextId::RenderVSyncUnavailable),true);
    const int fps=gUserSettings.GetFpsLimit();
    if (fps) Platform::TextFormatSecure(text,gClientText.Get(ClientTextId::RenderFps),fps);
    else Platform::TextCopySecure(text,gClientText.Get(ClientTextId::RenderUnlimited));
    RenderSelector((float)RowY(row++),text,fps==0 || fps>25,fps!=0);
    // DESVIACION: submenú con las opciones gráficas y el Antilag.
    char advanced[96];
    Platform::TextFormatSecure(advanced, "%s >", gClientText.Get(ClientTextId::OptionsAdvanced));
    RenderButton((float)RowY(row++), advanced);
    RenderButton((float)RowY(row), GlobalText[925]);
}

// ── Avanzado ────────────────────────────────────────────────────────────────
// DESVIACION: agrupa las opciones gráficas y el Antilag, que van de la mano.
void COptionsMenu::RenderAdvanced()
{
    int row = 0;
    RenderButton((float)RowY(row++), gClientText.Get(ClientTextId::OptionsAdvanced), true);
    char text[96];
    Platform::TextFormatSecure(text, "%s >", gClientText.Get(ClientTextId::OptionsGraphics));
    RenderButton((float)RowY(row++), text);
    Platform::TextFormatSecure(text, "%s >", gClientText.Get(ClientTextId::OptionsLighting));
    RenderButton((float)RowY(row++), text);
    Platform::TextFormatSecure(text, "%s >", GlobalText[926]);
    RenderButton((float)RowY(row++), text);
    RenderButton((float)RowY(row), GlobalText[925]);
}

bool COptionsMenu::UpdateAdvanced()
{
    int row = 1;
    bool clicked;
    if (UpdateToggle(RowY(row++), clicked)) { if (clicked) m_Page = PAGE_GRAPHICS; return true; }
    if (UpdateToggle(RowY(row++), clicked)) { if (clicked) m_Page = PAGE_LIGHTING; return true; }
    if (UpdateToggle(RowY(row++), clicked)) { if (clicked) m_Page = PAGE_ANTILAG; return true; }
    if (!UpdateToggle(RowY(row), clicked)) return false;
    if (clicked) m_Page = PAGE_SCREEN;
    return true;
}

// En el navegador el render es siempre WebGPU (el navegador elige Vulkan,
// D3D o Metal por debajo): no hay backend que elegir.
#if defined(MU_RENDER_WEBGPU) && !defined(__EMSCRIPTEN__)
#define MU_BACKEND_SELECTOR 1
#endif
#ifdef MU_BACKEND_SELECTOR
namespace {
// Siguiente backend disponible en la dirección `step` (+1/-1); -1 si no hay.
int NextRenderBackend(int from, int step)
{
    for (int i = from + step; i >= 0 && i < static_cast<int>(RenderBackendPreference::Count); i += step)
        if (CUserSettings::IsRenderBackendAvailable(static_cast<RenderBackendPreference>(i))) return i;
    return -1;
}
}
#endif

// ── Gráficos ────────────────────────────────────────────────────────────────
// DESVIACION: backend de render, calidad de texturas, nitidez, antialiasing y
// desacople del render. Lo que se aplica al reiniciar lo avisa la última fila.
void COptionsMenu::RenderGraphics()
{
    int row = 0;
    char text[96];
    RenderButton((float)RowY(row++), gClientText.Get(ClientTextId::OptionsGraphics), true);
#ifdef MU_BACKEND_SELECTOR
    // Backend de render (OpenGL o WebGPU sobre D3D12/D3D11/Vulkan).
    const auto backend = gUserSettings.GetRenderBackend();
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::RenderBackend), CUserSettings::RenderBackendName(backend));
    RenderSelector((float)RowY(row++), text, NextRenderBackend(static_cast<int>(backend), -1) >= 0,
        NextRenderBackend(static_cast<int>(backend), 1) >= 0);
#endif
    // Calidad de texturas (mipmaps y filtrado bicúbico).
    static const char* const textureNames[3] = { "Original", "Mipmaps", "Mipmaps + bicubic" };
    const int texture = gUserSettings.GetTextureQuality();
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::TextureQuality), textureNames[texture]);
    RenderSelector((float)RowY(row++), text, texture > 0, texture < 2);
    // DESVIACION: versiones -hd al lado de los archivos clásicos.
    RenderToggle((float)RowY(row++), gClientText.Get(ClientTextId::HDTextures), gUserSettings.GetHDTextures());
    // DESVIACION: nitidez de la imagen 3D.
    static const char* const sharpnessNames[4] = { "Off", "1", "2", "3" };
    const int sharpness = gUserSettings.GetSharpness();
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::Sharpness), sharpnessNames[sharpness]);
    RenderSelector((float)RowY(row++), text, sharpness > 0, sharpness < 3);
    // DESVIACION: antialiasing FXAA de la imagen 3D.
    static const char* const antialiasingNames[4] = { "Off", "FXAA", "MSAA 4x", "MSAA 4x + FXAA" };
    const int antialiasing = gUserSettings.GetAntialiasingLevel();
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::Antialiasing), antialiasingNames[antialiasing]);
    RenderSelector((float)RowY(row++), text, antialiasing > 0, antialiasing < 3);
    // DESVIACION: sombras proyectadas (sólo WebGPU por ahora).
    static const char* const shadowNames[3] = { "Off", "1", "2" };
    const int shadows = gUserSettings.GetShadows();
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::Shadows), shadowNames[shadows]);
    RenderSelector((float)RowY(row++), text, shadows > 0, shadows < 2);
    // DESVIACION: distancia de dibujado.
    static const char* const distanceNames[4] = { "Normal", "x1.3", "x1.6", "x2" };
    const int distance = gUserSettings.GetDrawDistance();
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::DrawDistance), distanceNames[distance]);
    RenderSelector((float)RowY(row++), text, distance > 0, distance < 3);
    RenderToggle((float)RowY(row++),gClientText.Get(ClientTextId::RenderDecoupled),gUserSettings.GetRenderDecoupled());
    if (gUserSettings.RestartPending())
        RenderButton((float)RowY(row++), gClientText.Get(ClientTextId::RenderBackendRestart), true);
    RenderButton((float)RowY(row), GlobalText[925]);
}

bool COptionsMenu::UpdateScreen()
{
    int row = 1;
    bool clicked;
    const bool windowMode = gWindow.IsWindowMode(), borderless = gWindow.IsBorderless();
    const int resolution = CurrentResolution();
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) ApplyScreen(!windowMode, borderless, resolution);
        return true;
    }
    if (ShowBorderless()) {
        if (UpdateToggle(RowY(row++), clicked)) {
            if (clicked) ApplyScreen(windowMode, !borderless, resolution);
            return true;
        }
    }
    // Fuera de la tabla (resolución del registro): la flecha va a la primera.
    const int step = UpdateSelector(RowY(row++), resolution > 0 && NextResolution(resolution, -1) >= 0,
                                    NextResolution(resolution, 1) >= 0);
    if (step != INT_MIN) {
        const int next = step ? NextResolution(resolution, step > 0 ? 1 : -1) : -1;
        if (next >= 0) ApplyScreen(windowMode, borderless, next);
        return true;
    }
    if (UpdateToggle(RowY(row++),clicked)) {
        if (clicked) m_VSyncUnavailable=!gUserSettings.SetPresentation(gUserSettings.GetRenderDecoupled(),!gUserSettings.GetVSync(),gUserSettings.GetFpsLimit());
        return true;
    }
    if (m_VSyncUnavailable && UpdateToggle(RowY(row++),clicked)) return true;
    const int fps=gUserSettings.GetFpsLimit();
    const int fpsStep=UpdateSelector(RowY(row++),fps==0 || fps>25,fps!=0);
    if (fpsStep!=INT_MIN) {
        if (fpsStep) gUserSettings.SetPresentation(gUserSettings.GetRenderDecoupled(),gUserSettings.GetVSync(),AdjacentRenderLimit(fps,fpsStep));
        return true;
    }
    if (UpdateToggle(RowY(row++), clicked)) { if (clicked) m_Page = PAGE_ADVANCED; return true; }
    if (!UpdateToggle(RowY(row), clicked)) return false;
    if (clicked) m_Page = PAGE_MAIN;
    return true;
}

bool COptionsMenu::UpdateGraphics()
{
    int row = 1;
    bool clicked;
#ifdef MU_BACKEND_SELECTOR
    const int backend = static_cast<int>(gUserSettings.GetRenderBackend());
    const int backendStep = UpdateSelector(RowY(row++), NextRenderBackend(backend, -1) >= 0, NextRenderBackend(backend, 1) >= 0);
    if (backendStep != INT_MIN) {
        const int next = backendStep ? NextRenderBackend(backend, backendStep > 0 ? 1 : -1) : -1;
        if (next >= 0) gUserSettings.SetRenderBackend(static_cast<RenderBackendPreference>(next));
        return true;
    }
#endif
    const int texture = gUserSettings.GetTextureQuality();
    const int textureStep = UpdateSelector(RowY(row++), texture > 0, texture < 2);
    if (textureStep != INT_MIN) {
        if (textureStep) gUserSettings.SetTextureQuality(texture + (textureStep > 0 ? 1 : -1));
        return true;
    }
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) gUserSettings.SetHDTextures(!gUserSettings.GetHDTextures());
        return true;
    }
    const int sharpness = gUserSettings.GetSharpness();
    const int sharpnessStep = UpdateSelector(RowY(row++), sharpness > 0, sharpness < 3);
    if (sharpnessStep != INT_MIN) {
        if (sharpnessStep) gUserSettings.SetSharpness(sharpness + (sharpnessStep > 0 ? 1 : -1));
        return true;
    }
    const int antialiasing = gUserSettings.GetAntialiasingLevel();
    const int antialiasingStep = UpdateSelector(RowY(row++), antialiasing > 0, antialiasing < 3);
    if (antialiasingStep != INT_MIN) {
        if (antialiasingStep) gUserSettings.SetAntialiasingLevel(antialiasing + (antialiasingStep > 0 ? 1 : -1));
        return true;
    }
    const int shadows = gUserSettings.GetShadows();
    const int shadowStep = UpdateSelector(RowY(row++), shadows > 0, shadows < 2);
    if (shadowStep != INT_MIN) {
        if (shadowStep) gUserSettings.SetShadows(shadows + (shadowStep > 0 ? 1 : -1));
        return true;
    }
    const int distance = gUserSettings.GetDrawDistance();
    const int distanceStep = UpdateSelector(RowY(row++), distance > 0, distance < 3);
    if (distanceStep != INT_MIN) {
        if (distanceStep) gUserSettings.SetDrawDistance(distance + (distanceStep > 0 ? 1 : -1));
        return true;
    }
    if (UpdateToggle(RowY(row++),clicked)) {
        if (clicked) gUserSettings.SetPresentation(!gUserSettings.GetRenderDecoupled(),gUserSettings.GetVSync(),gUserSettings.GetFpsLimit());
        return true;
    }
    if (gUserSettings.RestartPending() && UpdateToggle(RowY(row++), clicked)) return true;
    if (!UpdateToggle(RowY(row), clicked)) return false;
    if (clicked) m_Page = PAGE_ADVANCED;
    return true;
}

// ── Iluminación ─────────────────────────────────────────────────────────────
// DESVIACION: iluminación mejorada (sólo WebGPU; con GL no hace nada). Todo
// se aplica en caliente.
void COptionsMenu::RenderLighting()
{
    int row = 0;
    char text[96];
    RenderButton((float)RowY(row++), gClientText.Get(ClientTextId::OptionsLighting), true);
    const char* const brightnessNames[4] = { gClientText.Get(ClientTextId::BrightnessOriginal), "1", "2", "3" };
    const int brightness = gUserSettings.GetBrightness();
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::Brightness), brightnessNames[brightness]);
    RenderSelector((float)RowY(row++), text, brightness > 0, brightness < 3);
    const char* const lightNames[3] = { "Off", gClientText.Get(ClientTextId::LightsConservative),
                                        gClientText.Get(ClientTextId::LightsContrast) };
    const int lights = gUserSettings.GetDynamicLights();
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::DynamicLights), lightNames[lights]);
    RenderSelector((float)RowY(row++), text, lights > 0, lights < 2);
    static const char* const bloomNames[3] = { "Off", "1", "2" };
    const int bloom = gUserSettings.GetBloom();
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::Bloom), bloomNames[bloom]);
    RenderSelector((float)RowY(row++), text, bloom > 0, bloom < 2);
    RenderToggle((float)RowY(row++), gClientText.Get(ClientTextId::SkyOption), gUserSettings.GetSky());
    const char* const underwaterNames[3] = { "Off", gClientText.Get(ClientTextId::UnderwaterNoWobble), "On" };
    const int underwater = gUserSettings.GetUnderwater();
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::Underwater), underwaterNames[underwater]);
    RenderSelector((float)RowY(row++), text, underwater > 0, underwater < 2);
    RenderToggle((float)RowY(row++), gClientText.Get(ClientTextId::WorldWater), gUserSettings.GetWorldWater());
    RenderButton((float)RowY(row), GlobalText[925]);
}

bool COptionsMenu::UpdateLighting()
{
    int row = 1;
    bool clicked;
    const int brightness = gUserSettings.GetBrightness();
    const int brightnessStep = UpdateSelector(RowY(row++), brightness > 0, brightness < 3);
    if (brightnessStep != INT_MIN) {
        if (brightnessStep) gUserSettings.SetBrightness(brightness + (brightnessStep > 0 ? 1 : -1));
        return true;
    }
    const int lights = gUserSettings.GetDynamicLights();
    const int lightStep = UpdateSelector(RowY(row++), lights > 0, lights < 2);
    if (lightStep != INT_MIN) {
        if (lightStep) gUserSettings.SetDynamicLights(lights + (lightStep > 0 ? 1 : -1));
        return true;
    }
    const int bloom = gUserSettings.GetBloom();
    const int bloomStep = UpdateSelector(RowY(row++), bloom > 0, bloom < 2);
    if (bloomStep != INT_MIN) {
        if (bloomStep) gUserSettings.SetBloom(bloom + (bloomStep > 0 ? 1 : -1));
        return true;
    }
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) gUserSettings.SetSky(!gUserSettings.GetSky());
        return true;
    }
    const int underwater = gUserSettings.GetUnderwater();
    const int underwaterStep = UpdateSelector(RowY(row++), underwater > 0, underwater < 2);
    if (underwaterStep != INT_MIN) {
        if (underwaterStep) gUserSettings.SetUnderwater(underwater + (underwaterStep > 0 ? 1 : -1));
        return true;
    }
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) gUserSettings.SetWorldWater(!gUserSettings.GetWorldWater());
        return true;
    }
    if (!UpdateToggle(RowY(row), clicked)) return false;
    if (clicked) m_Page = PAGE_ADVANCED;
    return true;
}

// ── Visión y teclado ────────────────────────────────────────────
// DESVIACION: la vista de la cámara (CameraView.h), con qué se camina
// (KeyboardControls.h) y a qué velocidad gira la cámara (Camera3D.h).  Con la interfaz
// táctil, sólo las vistas de siempre.
static int LastView() { return gWindow.IsTouchHud() ? CameraView::Far : CameraView::First; }

void COptionsMenu::RenderView()
{
    static const ClientTextId views[CameraView::Count] = {
        ClientTextId::ViewNormal, ClientTextId::ViewNear, ClientTextId::ViewFar, ClientTextId::ViewFirst };
    static const ClientTextId walks[MAX_WALK_MODE] = {
        ClientTextId::WalkMouseAndKeyboard, ClientTextId::WalkKeyboard, ClientTextId::WalkMouse };
    int row = 0;
    char text[96];
    RenderButton((float)RowY(row++), gClientText.Get(ClientTextId::OptionsView), true);
    const int view = gCamera3D.GetView();
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::CameraView), gClientText.Get(views[view]));
    RenderSelector((float)RowY(row++), text, view > 0, view < LastView());
    if (!gWindow.IsTouchHud()) {
        const int walk = gUserSettings.GetWalkMode();
        Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::WalkMode), gClientText.Get(walks[walk]));
        RenderSelector((float)RowY(row++), text, walk > 0, walk < MAX_WALK_MODE - 1);
        const int look = gUserSettings.GetLookSpeed();
        Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::LookSpeed), look);
        RenderSelector((float)RowY(row++), text, look > 1, look < 9);
    }
    RenderButton((float)RowY(row), GlobalText[925]);
}

bool COptionsMenu::UpdateView()
{
    int row = 1;
    const int view = gCamera3D.GetView();
    const int viewStep = UpdateSelector(RowY(row++), view > 0, view < LastView());
    if (viewStep != INT_MIN) {
        if (viewStep) gCamera3D.SetView(view + (viewStep > 0 ? 1 : -1));
        return true;
    }
    if (!gWindow.IsTouchHud()) {
        const int walk = gUserSettings.GetWalkMode();
        const int walkStep = UpdateSelector(RowY(row++), walk > 0, walk < MAX_WALK_MODE - 1);
        if (walkStep != INT_MIN) {
            if (walkStep) gUserSettings.SetWalkMode(walk + (walkStep > 0 ? 1 : -1));
            return true;
        }
        const int look = gUserSettings.GetLookSpeed();
        const int lookStep = UpdateSelector(RowY(row++), look > 1, look < 9);
        if (lookStep != INT_MIN) {
            if (lookStep) gUserSettings.SetLookSpeed(look + (lookStep > 0 ? 1 : -1));
            return true;
        }
    }
    bool clicked;
    if (!UpdateToggle(RowY(row), clicked)) return false;
    if (clicked) m_Page = PAGE_MAIN;
    return true;
}

// ── Fuente ──────────────────────────────────────────────────────────────────
// Familia (fuentes instaladas), negrita, cursiva, tamaño 1..25 y reiniciar.
// DESVIACION: "Reiniciar fuente" del DLL volvía a Verdana 13; acá borra [Font]
// y vuelve la fuente del 0.97k (Arial con el alto según la resolución).
namespace {
// Configuración vigente: la de [Font] o, sin ella, la que armó CFont.
UserFontSettings CurrentFont()
{
    UserFontSettings font = gUserSettings.GetFont();
    if (!font.present) {
        font = UserFontSettings{};
        Platform::TextCopySecure(font.faceName, "Arial");
        font.height = gFont.GetHeight();
#ifdef __EMSCRIPTEN__
        // Sin [Font] la letra ya va suavizada (CFont::CreatePortableFonts):
        // cambiar la negrita o el tamaño no tiene que sacarle el suavizado.
        font.quality = ANTIALIASED_QUALITY;
#endif
    }
    return font;
}
void ApplyFont(const UserFontSettings& font)
{
    gUserSettings.SetFont(font);
    gFont.Reload(gWindow.GetWidth());
}
}

void COptionsMenu::RenderFont()
{
    const UserFontSettings font = CurrentFont();
    const int face = gFont.FindFace(font.faceName);
    int row = 0;
    RenderButton((float)RowY(row++), GlobalText[921], true);
    RenderSelector((float)RowY(row++), font.faceName, face != 0, face < gFont.GetFaceCount() - 1);
    RenderToggle((float)RowY(row++), gClientText.Get(ClientTextId::FontBold), font.bold != 0);
    RenderToggle((float)RowY(row++), gClientText.Get(ClientTextId::FontItalic), font.italic != 0);
    char text[16];
    Platform::TextFormatSecure(text, "%d", font.height);
    RenderSelector((float)RowY(row++), text, font.height > 1, font.height < MAX_FONT_HEIGHT);
#ifdef MU_SDL_FONTS
    // DESVIACION (Fase 4): sólo existen en el renderer de texto propio.
    RenderToggle((float)RowY(row++), gClientText.Get(ClientTextId::FontSmooth), font.quality != NONANTIALIASED_QUALITY);
    RenderToggle((float)RowY(row++), gClientText.Get(ClientTextId::FontShadow), gUserSettings.GetTextShadow());
    RenderToggle((float)RowY(row++), gClientText.Get(ClientTextId::FontOutline), gUserSettings.GetTextOutline());
    RenderToggle((float)RowY(row++), gClientText.Get(ClientTextId::FontColorEmoji), gUserSettings.GetColorEmoji());
#endif
    RenderButton((float)RowY(row++), GlobalText[924]);
    RenderButton((float)RowY(row), GlobalText[925]);
}

bool COptionsMenu::UpdateFont()
{
    UserFontSettings font = CurrentFont();
    const int face = gFont.FindFace(font.faceName);
    int row = 1;
    bool clicked;
    int step = UpdateSelector(RowY(row++), face != 0, face < gFont.GetFaceCount() - 1);
    if (step != INT_MIN) {
        if (step) {
            // Una fuente fuera de la lista arranca desde la primera.
            Platform::TextCopySecure(font.faceName, gFont.GetFaceName(face < 0 ? 0 : face + step));
            ApplyFont(font);
        }
        return true;
    }
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) { font.bold = !font.bold; ApplyFont(font); }
        return true;
    }
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) { font.italic = !font.italic; ApplyFont(font); }
        return true;
    }
    step = UpdateSelector(RowY(row++), font.height > 1, font.height < MAX_FONT_HEIGHT);
    if (step != INT_MIN) {
        if (step) { font.height += step; ApplyFont(font); }
        return true;
    }
#ifdef MU_SDL_FONTS
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) {
            font.quality = font.quality != NONANTIALIASED_QUALITY ? NONANTIALIASED_QUALITY : ANTIALIASED_QUALITY;
            ApplyFont(font);
        }
        return true;
    }
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) gUserSettings.SetTextEffects(!gUserSettings.GetTextShadow(), gUserSettings.GetTextOutline(), gUserSettings.GetColorEmoji());
        return true;
    }
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) gUserSettings.SetTextEffects(gUserSettings.GetTextShadow(), !gUserSettings.GetTextOutline(), gUserSettings.GetColorEmoji());
        return true;
    }
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) {
            gUserSettings.SetTextEffects(gUserSettings.GetTextShadow(), gUserSettings.GetTextOutline(), !gUserSettings.GetColorEmoji());
            gFont.Reload(gWindow.GetWidth());   // las fuentes ya elegidas por carácter se olvidan
        }
        return true;
    }
#endif
    if (UpdateToggle(RowY(row++), clicked)) {
        if (clicked) { gUserSettings.ResetFont(); gFont.Reload(gWindow.GetWidth()); }
        return true;
    }
    if (!UpdateToggle(RowY(row), clicked)) return false;
    if (clicked) m_Page = PAGE_MAIN;
    return true;
}
