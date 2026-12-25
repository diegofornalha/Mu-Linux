#include "stdafx.h"
#include "ui/AccountWindow.h"
#include "ui/QrCode.h"
#include "ui/PanelAnchor.h"
#include "ui/GameSkin.h"
#include "ui/UIState.h"
#include "assets/text/ClientText.h"
#include "net/Network.h"
#include "net/Protocol/GameServerProtocol.h"
#include "render/Gfx.h"
#include "platform/Text.h"
#include "platform/ITimer.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "globals.h"
#include "functions.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace AccountWindow {
namespace {

enum class Mode { Closed, Register, Lost, Change, App, Prompt, Done };

// Lo que va en cada campo de texto.
enum class Kind { Account, Password, Secondary, Code };

struct Field {
    ClientTextId label;
    Kind kind;
    std::string text;
};

// Coordenadas lógicas (640x480).
// Dentro del juego la ventana es la caja de mensajes; en el login, la ventana
// de cuenta nueva del cliente original (Logo/0New_Account01/02.tga).
constexpr int GameWidth = 220;
constexpr int LoginWidth = 256, LoginHeight = 333;
constexpr int TexHoverFlat = 0xD;      // 0On_Botton    70x19
constexpr int TexHoverStone = 0xE;     // 0On_Botton2   70x20
constexpr int TexTextBox = 0xF;        // 0Text_Box    124x16
constexpr int TexWindowTop = 0x10;     // 0New_Account01 256x256
constexpr int TexWindowBottom = 0x11;  // 0New_Account02 256x77 en 256x128
constexpr int TitleHeight = 20;
constexpr int FieldHeight = 18;
constexpr int FieldStep = 36;          // etiqueta + campo
constexpr int ButtonWidth = 70, ButtonHeight = 19;
constexpr int QrPixels = 124;          // lado del QR en pantalla, con su borde blanco
constexpr int QrBorder = 4;            // módulos de borde blanco

// Los tres botones sin uso del panel de la cuenta (Logo/0Account_new.tga),
// relativos a la esquina del panel: a la izquierda del de entrar, y los dos
// de la fila de abajo.
constexpr int PanelX = 195;
constexpr int LoginButtons = 4;
constexpr Ui::Rect LoginButton[LoginButtons] = {
    { PanelX + 52, 95, 70, 19 },       // crear cuenta
    { PanelX + 52, 118, 70, 19 },      // recuperar la contraseña
    { PanelX + 129, 118, 70, 19 },     // cambiar la contraseña
    { PanelX + 91, 141, 70, 19 },      // volver a la lista de servers
};
// El de la lista no usa GlobalText 382: "Selecionar servidor" no entra en 70.
constexpr ClientTextId LoginButtonText[LoginButtons] = {
    ClientTextId::AccRegister, ClientTextId::AccLostPassword, ClientTextId::AccChangePassword, ClientTextId::AccServerList
};
constexpr int HoverTexture = 0xD;      // el resaltado del botón de entrar

// DESVIACION: la contraseña secundaria y la app no se ofrecen.  Si el server la
// pide igual (una cuenta que todavía la tenga), el pedido en el juego sigue.
constexpr bool OffersSecondary = false;

Mode s_Mode = Mode::Closed;
bool s_InGame = false;                 // abierta por el pedido del server, no desde el login
std::vector<Field> s_Fields;

bool LoginSkin() { return !s_InGame; }
int W() { return LoginSkin() ? LoginWidth : GameWidth; }
int FX() { return LoginSkin() ? 18 : 20; }
int FW() { return W() - 2 * FX(); }

int s_Focus = 0;
int s_Protection = 0;                  // 0 ninguna, 1 contraseña, 2 app (sólo en el alta)
bool s_Waiting = false;
ClientTextId s_Status = ClientTextId::Count;
bool s_StatusOk = false;
std::string s_Account;                 // la del alta, para el QR y para dejarla en el login
std::string s_Secret;
unsigned s_QrTexture = 0;
bool s_QrReady = false;
int s_PromptMode = 1;                  // modo de la secundaria de la cuenta (1 contraseña, 2 app)
DWORD s_LastKeepAlive = 0;

// El server corta a los 30 segundos una conexión que no entró con una cuenta.
constexpr DWORD KeepAliveMs = 10000;

bool Inside(int x, int y, int w, int h)
{
    return Ui::Rect{x, y, w, h}.Contains((int)MouseX, (int)MouseY);
}

void Centered(int x, int y, const char* text, int width)
{
    RenderText(x, y, const_cast<char*>(text), (int)(width * gWindow.GetWidth() / 640), 1, nullptr);
}

void LeftText(int x, int y, const char* text)
{
    RenderText(x, y, const_cast<char*>(text), 0, 0, nullptr);
}

void Rect(float x, float y, float w, float h, float r, float g, float b, float a)
{
    EnableAlphaTest(true);
    Gfx::Color4f(r, g, b, a);
    GL_DrawRect(x, y, w, h);
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
    GL_ResetState();
}

const char* Text(ClientTextId id) { return gClientText.Get(id); }

int MaxLength(Kind kind)
{
    return kind == Kind::Code ? 6 : 10;
}

bool Hidden(Kind kind)
{
    return kind == Kind::Password || kind == Kind::Secondary;
}

void SetStatus(ClientTextId id, bool ok = false)
{
    s_Status = id;
    s_StatusOk = ok;
}

// La ventana sólo muestra un aviso, con un único botón que la cierra.
bool OnlyNotice()
{
    return s_Mode == Mode::Done || (s_Mode == Mode::Lost && !OffersSecondary);
}

bool HasSecondaryField()
{
    return s_Mode == Mode::Register && s_Protection == 1;
}

// Los campos del modo actual.  En el alta, el de la secundaria sólo está con
// la protección por contraseña.
void BuildFields()
{
    std::vector<Field> old = std::move(s_Fields);
    s_Fields.clear();
    auto add = [&](ClientTextId label, Kind kind) {
        Field field{ label, kind, {} };
        for (const Field& before : old)
            if (before.label == label) field.text = before.text;
        s_Fields.push_back(field);
    };
    switch (s_Mode) {
    case Mode::Register:
        add(ClientTextId::AccAccount, Kind::Account);
        add(ClientTextId::AccPassword, Kind::Password);
        add(ClientTextId::AccPasswordAgain, Kind::Password);
        if (s_Protection == 1) add(ClientTextId::AccSecondary, Kind::Secondary);
        break;
    case Mode::Lost:
        if (!OffersSecondary) break;             // sin la secundaria, sólo el aviso
        add(ClientTextId::AccAccount, Kind::Account);
        add(ClientTextId::AccSecondaryOrCode, Kind::Secondary);
        add(ClientTextId::AccNewPassword, Kind::Password);
        add(ClientTextId::AccNewPasswordAgain, Kind::Password);
        break;
    case Mode::Change:
        add(ClientTextId::AccAccount, Kind::Account);
        add(ClientTextId::AccCurrentPassword, Kind::Password);
        add(ClientTextId::AccNewPassword, Kind::Password);
        add(ClientTextId::AccNewPasswordAgain, Kind::Password);
        if (OffersSecondary) add(ClientTextId::AccSecondaryOrCode, Kind::Secondary);
        break;
    case Mode::App:
        add(ClientTextId::AccAppCode, Kind::Code);
        break;
    case Mode::Prompt:
        add(s_PromptMode == 2 ? ClientTextId::AccAppCode : ClientTextId::SecTitle, s_PromptMode == 2 ? Kind::Code : Kind::Secondary);
        break;
    default:
        break;
    }
    s_Focus = (std::min)(s_Focus, (std::max)(0, (int)s_Fields.size() - 1));
}

void Open(Mode mode, bool inGame)
{
    s_Mode = mode;
    s_InGame = inGame;
    s_Fields.clear();
    s_Focus = 0;
    s_Protection = 0;
    s_Waiting = false;
    s_Status = ClientTextId::Count;
    BuildFields();
}

ClientTextId Title()
{
    switch (s_Mode) {
    case Mode::Register: return ClientTextId::AccNewAccount;
    case Mode::Lost: return ClientTextId::AccLostPassword;
    case Mode::Change: return ClientTextId::AccChangePassword;
    case Mode::App: return ClientTextId::AccAuthenticator;
    case Mode::Prompt: return ClientTextId::SecTitle;
    default: return ClientTextId::AccAccount;
    }
}

// Alto de la ventana y posición de cada parte, de arriba hacia abajo.
struct Layout {
    int x, y, height;
    int fieldsY;         // primera etiqueta
    int protectionY;     // fila de protección (alta) o -1
    int qrY;             // QR (modo app) o -1
    int statusY;
    int buttonsY;
};

Layout MakeLayout()
{
    Layout l{};
    int at = LoginSkin() ? 38 : TitleHeight + 10;
    l.qrY = -1;
    l.protectionY = -1;
    if (s_Mode == Mode::App) {
        l.qrY = at + 14;
        at = l.qrY + QrPixels + 6 + 24;      // el QR y las dos líneas del secreto
    }
    if (s_Mode == Mode::Prompt) at += 14;    // la línea que explica el pedido
    l.fieldsY = at;
    // En el alta la protección va antes del campo de la secundaria.
    int rows = (int)s_Fields.size();
    if (s_Mode == Mode::Register && OffersSecondary) {
        const int before = 3;
        l.protectionY = at + before * FieldStep;
        at = l.protectionY + FieldStep + (rows - before) * FieldStep;
    } else if (!OnlyNotice()) {
        at += rows * FieldStep;
    } else {
        at += 30;
    }
    l.statusY = at;
    l.buttonsY = at + 18;
    l.height = l.buttonsY + ButtonHeight + 10;
    if (LoginSkin()) {                       // la ventana es fija y los botones vienen en la textura
        l.statusY = 280;
        l.buttonsY = 256 + 45;
        l.height = LoginHeight;
    }
    l.x = (640 - W()) / 2;
    l.y = (std::max)(4, (480 - l.height) / 2);
    if (LoginSkin()) l.y = 480 - LoginHeight;   // tapa el panel del login, que queda debajo
    return l;
}

int FieldY(const Layout& l, int index)
{
    int y = l.y + l.fieldsY + index * FieldStep;
    if (s_Mode == Mode::Register && index >= 3) y += FieldStep;   // después de la fila de protección
    return y;
}

Ui::Rect ProtectionButton(const Layout& l, int index)
{
    if (LoginSkin()) return { l.x + (W() - 3 * 70 - 2 * 5) / 2 + index * 75, l.y + l.protectionY + 13, 70, 19 };
    const int w = (FW() - 8) / 3;
    return { l.x + FX() + index * (w + 4), l.y + l.protectionY + 13, w, 18 };
}

Ui::Rect ActionButton(const Layout& l, int index)   // 0 cancelar/volver, 1 aceptar
{
    if (LoginSkin()) {
        if (OnlyNotice()) index = 1;
        return { l.x + 43 + index * 100, l.y + l.buttonsY, 70, 20 };
    }
    if (OnlyNotice()) return { l.x + (W() - ButtonWidth) / 2, l.y + l.buttonsY, ButtonWidth, ButtonHeight };
    const int gap = 16;
    const int left = l.x + (W() - 2 * ButtonWidth - gap) / 2;
    return { left + index * (ButtonWidth + gap), l.y + l.buttonsY, ButtonWidth, ButtonHeight };
}

bool IsAlnum(const std::string& text)
{
    for (char c : text)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return false;
    return true;
}

// Los textos van con el mismo XOR que la cuenta y la contraseña del login.
void PutText(char (&out)[10], const std::string& text)
{
    static const BYTE kArgXor[3] = { 0xFC, 0xCF, 0xAB };
    BYTE raw[10] = {};
    memcpy(raw, text.data(), (std::min)(text.size(), sizeof(raw)));
    for (int i = 0; i < 10; i++) out[i] = (char)(raw[i] ^ kArgXor[i % 3]);
}

void SendAccount(BYTE op, BYTE mode, const std::string& account, const std::string& password,
                 const std::string& newPassword, const std::string& secondary)
{
    Proto::PMSG_ACCOUNT_SECURITY_RECV out{};
    out.header.type = 0xC1;
    out.header.size = (std::uint8_t)sizeof(out);
    out.header.head = 0xF1;
    out.header.subh = 0x10;
    out.op = op;
    out.mode = mode;
    PutText(out.account, account);
    PutText(out.password, password);
    PutText(out.newPassword, newPassword);
    PutText(out.secondary, secondary);
    BYTE pkt[sizeof(out)];
    memcpy(pkt, &out, sizeof(out));
    gNetwork.Send(pkt, sizeof(pkt));
    s_LastKeepAlive = Platform::GetTimer().Ticks();
    if (op == Proto::ACCOUNT_OP_KEEP_ALIVE) return;
    s_Waiting = true;
    SetStatus(ClientTextId::AccWait, true);
}

void SendVerify(const std::string& secondary)
{
    Proto::PMSG_SECURITY_VERIFY_RECV out{};
    out.header.type = 0xC1;
    out.header.size = (std::uint8_t)sizeof(out);
    out.header.head = 0xF3;
    out.header.subh = 0xC0;
    PutText(out.secondary, secondary);
    BYTE pkt[sizeof(out)];
    memcpy(pkt, &out, sizeof(out));
    gNetwork.Send(pkt, sizeof(pkt));
    s_Waiting = true;
    SetStatus(ClientTextId::AccWait, true);
}

const std::string& FieldText(ClientTextId label)
{
    static const std::string empty;
    for (const Field& field : s_Fields)
        if (field.label == label) return field.text;
    return empty;
}

void Submit()
{
    if (s_Waiting) return;
    if (OnlyNotice()) { Close(); return; }

    const std::string& account = FieldText(ClientTextId::AccAccount);
    switch (s_Mode) {
    case Mode::Register: {
        const std::string& password = FieldText(ClientTextId::AccPassword);
        const std::string& secondary = FieldText(ClientTextId::AccSecondary);
        if (account.size() < 4 || password.size() < 6) { SetStatus(ClientTextId::AccErrLength); return; }
        if (!IsAlnum(account)) { SetStatus(ClientTextId::AccErrSyntax); return; }
        if (password != FieldText(ClientTextId::AccPasswordAgain)) { SetStatus(ClientTextId::AccErrMismatch); return; }
        if (s_Protection == 1 && secondary.size() < 4) { SetStatus(ClientTextId::AccErrSecondaryLength); return; }
        s_Account = account;
        SendAccount(Proto::ACCOUNT_OP_REGISTER, (BYTE)s_Protection, account, password, "", s_Protection == 1 ? secondary : "");
        break;
    }
    case Mode::Lost: {
        const std::string& password = FieldText(ClientTextId::AccNewPassword);
        if (account.empty() || password.size() < 6) { SetStatus(ClientTextId::AccErrLength); return; }
        if (password != FieldText(ClientTextId::AccNewPasswordAgain)) { SetStatus(ClientTextId::AccErrMismatch); return; }
        s_Account = account;
        SendAccount(Proto::ACCOUNT_OP_LOST_PASSWORD, 0, account, "", password, FieldText(ClientTextId::AccSecondaryOrCode));
        break;
    }
    case Mode::Change: {
        const std::string& password = FieldText(ClientTextId::AccNewPassword);
        if (account.empty() || password.size() < 6) { SetStatus(ClientTextId::AccErrLength); return; }
        if (password != FieldText(ClientTextId::AccNewPasswordAgain)) { SetStatus(ClientTextId::AccErrMismatch); return; }
        s_Account = account;
        SendAccount(Proto::ACCOUNT_OP_CHANGE_PASSWORD, 0, account, FieldText(ClientTextId::AccCurrentPassword), password,
                    FieldText(ClientTextId::AccSecondaryOrCode));
        break;
    }
    case Mode::App:
        if (FieldText(ClientTextId::AccAppCode).size() != 6) { SetStatus(ClientTextId::AccErrSecondary); return; }
        SendAccount(Proto::ACCOUNT_OP_CONFIRM_APP, 2, "", "", "", FieldText(ClientTextId::AccAppCode));
        break;
    case Mode::Prompt:
        if (s_Fields.empty() || s_Fields[0].text.empty()) return;
        SendVerify(s_Fields[0].text);
        break;
    default:
        break;
    }
}

void Cancel()
{
    // Del QR se vuelve al alta, con lo escrito.
    if (s_Mode == Mode::App && !s_Waiting) {
        s_Mode = Mode::Register;
        s_Protection = 2;
        s_Status = ClientTextId::Count;
        s_Fields.clear();
        BuildFields();
        if (!s_Fields.empty()) s_Fields[0].text = s_Account;
        return;
    }
    Close();
}

void BuildQr()
{
    s_QrReady = false;
    std::vector<std::uint8_t> modules;
    const std::string address = "otpauth://totp/MU:" + s_Account + "?secret=" + s_Secret + "&issuer=MU";
    if (!QrCode::Encode(address, modules)) return;

    // Un texel por módulo, con el borde blanco que piden los lectores.
    const int side = QrCode::Size + 2 * QrBorder;
    constexpr int TexSize = 64;
    static std::uint8_t pixels[TexSize * TexSize * 4];
    memset(pixels, 0xFF, sizeof(pixels));
    for (int y = 0; y < QrCode::Size; y++) {
        for (int x = 0; x < QrCode::Size; x++) {
            if (!modules[(size_t)y * QrCode::Size + x]) continue;
            std::uint8_t* p = pixels + ((size_t)(y + QrBorder) * TexSize + (x + QrBorder)) * 4;
            p[0] = p[1] = p[2] = 0;
        }
    }
    (void)side;
    if (!s_QrTexture) s_QrTexture = Gfx::CreateTexture();
    Gfx::BindTexture(s_QrTexture);
    Gfx::TexImage2D(4, TexSize, TexSize, Gfx::Format::RGBA, pixels);
    Gfx::TexParameter(Gfx::TexParam::MagFilter, Gfx::TexValue::Nearest);
    Gfx::TexParameter(Gfx::TexParam::MinFilter, Gfx::TexValue::Nearest);
    Gfx::TexParameter(Gfx::TexParam::WrapS, Gfx::TexValue::Clamp);
    Gfx::TexParameter(Gfx::TexParam::WrapT, Gfx::TexValue::Clamp);
    CachTexture = 0xFFFFFFFF;   // la caché de BindTexture ya no vale
    s_QrReady = true;
}

ClientTextId ResultText(BYTE result)
{
    switch (result) {
    case Proto::ACCOUNT_RESULT_EXISTS: return ClientTextId::AccErrExists;
    case Proto::ACCOUNT_RESULT_BAD_SYNTAX: return ClientTextId::AccErrSyntax;
    case Proto::ACCOUNT_RESULT_IP_LIMIT: return ClientTextId::AccErrIpLimit;
    case Proto::ACCOUNT_RESULT_WRONG_SECONDARY: return ClientTextId::AccErrSecondary;
    case Proto::ACCOUNT_RESULT_WRONG_PASSWORD: return ClientTextId::AccErrPassword;
    case Proto::ACCOUNT_RESULT_NO_SECONDARY: return ClientTextId::AccErrNoSecondary;
    case Proto::ACCOUNT_RESULT_NO_ACCOUNT: return ClientTextId::AccErrNoAccount;
    case Proto::ACCOUNT_RESULT_TOO_MANY_TRIES: return ClientTextId::AccErrTries;
    case Proto::ACCOUNT_RESULT_DISABLED: return ClientTextId::AccErrDisabled;
    default: return ClientTextId::AccErrGeneric;
    }
}

void Button(const Ui::Rect& r, const char* text, bool selected = false)
{
    if (!LoginSkin()) { Ui::Skin::Button(r, text, selected); return; }
    const bool hover = r.Contains((int)MouseX, (int)MouseY);
    EnableAlphaTest(true);
    if (r.height == 20) {
        // Los de piedra vienen dibujados en la ventana: sólo el resaltado.
        Gfx::Color3f(1.0f, 1.0f, 1.0f);
        if (hover) GL_DrawTexture(TexHoverStone, (float)r.x, (float)r.y, 70.0f, 20.0f, 0.0f, 0.0f, 0.546875f, 0.625f, 1, 1);
    } else {
        const float shade = (selected || hover) ? 1.0f : 0.55f;
        Gfx::Color3f(shade, shade, shade);
        GL_DrawTexture(TexHoverFlat, (float)r.x, (float)r.y, 70.0f, 19.0f, 0.0f, 0.0f, 0.546875f, 0.59375f, 1, 1);
        Gfx::Color3f(1.0f, 1.0f, 1.0f);
    }
    m_dwTextColor = selected ? 0xFF00FFFFu : (hover ? 0xFFA0FFFFu : 0xFFD2E6FFu);
    Centered(r.x, r.y + 5, text, r.width);
}

void Frame(const Layout& l)
{
    if (!LoginSkin()) { Ui::Skin::Panel(l.x, l.y, W(), l.height); return; }
    EnableAlphaTest(true);
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    GL_DrawTexture(TexWindowTop, (float)l.x, (float)l.y, 256.0f, 256.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1, 1);
    GL_DrawTexture(TexWindowBottom, (float)l.x, (float)(l.y + 256), 256.0f, 77.0f, 0.0f, 0.0f, 1.0f, 77.0f / 128.0f, 1, 1);
}

void FieldBox(int x, int y, bool focus)
{
    if (!LoginSkin()) { Ui::Skin::Field(x, y, FW(), FieldHeight, focus); return; }
    EnableAlphaTest(true);
    const float shade = focus ? 1.0f : 0.75f;
    Gfx::Color3f(shade, shade, shade);
    GL_DrawTexture(TexTextBox, (float)x, (float)y, (float)FW(), (float)FieldHeight, 0.0f, 0.0f, 124.0f / 128.0f, 1.0f, 1, 1);
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
}

// Un click dentro de la ventana.
void Click(const Layout& l)
{
    for (int i = 0; i < (int)s_Fields.size(); i++) {
        if (Inside(l.x + FX(), FieldY(l, i) + 12, FW(), FieldHeight)) { s_Focus = i; return; }
    }
    if (s_Mode == Mode::Register && OffersSecondary && !s_Waiting) {
        for (int i = 0; i < 3; i++) {
            const Ui::Rect r = ProtectionButton(l, i);
            if (!r.Contains((int)MouseX, (int)MouseY)) continue;
            s_Protection = i;
            BuildFields();
            PlayBuffer(25, 0, 0);
            return;
        }
    }
    if (OnlyNotice()) {
        if (ActionButton(l, 0).Contains((int)MouseX, (int)MouseY)) { PlayBuffer(25, 0, 0); Close(); }
        return;
    }
    if (ActionButton(l, 0).Contains((int)MouseX, (int)MouseY)) { PlayBuffer(25, 0, 0); Cancel(); return; }
    if (ActionButton(l, 1).Contains((int)MouseX, (int)MouseY)) { PlayBuffer(25, 0, 0); Submit(); return; }
}

} // namespace

bool IsOpen() { return s_Mode != Mode::Closed; }

void Close()
{
    s_Mode = Mode::Closed;
    s_Fields.clear();
    s_Waiting = false;
    s_Status = ClientTextId::Count;
    s_Secret.clear();
    s_QrReady = false;
}

void Reset()
{
    Close();
    s_Account.clear();
}

bool HasTextFocus() { return IsOpen(); }

bool Area(int& x, int& y, int& width, int& height)
{
    if (!IsOpen()) return false;
    const Layout l = MakeLayout();
    x = l.x; y = l.y; width = W(); height = l.height;
    return true;
}

bool Contains(int x, int y)
{
    if (!IsOpen()) return false;
    const Layout l = MakeLayout();
    return Ui::Rect{l.x, l.y, W(), l.height}.Contains(x, y);
}

bool OnChar(int character)
{
    if (!IsOpen()) return false;
    if (character == 27) { Cancel(); return true; }             // Esc
    if (character == 13) { Submit(); return true; }             // Enter
    if (s_Fields.empty() || s_Waiting) return true;
    if (character == 9) {                                       // Tab
        s_Focus = (s_Focus + 1) % (int)s_Fields.size();
        return true;
    }
    Field& field = s_Fields[(size_t)s_Focus];
    if (character == 8) {                                       // Backspace
        if (!field.text.empty()) field.text.pop_back();
        return true;
    }
    if (character < 0x21 || character > 0x7E) return true;
    // Sin comillas ni barras: el server tampoco las acepta.
    if (character == '\'' || character == '"' || character == '\\' || character == '`') return true;
    if ((int)field.text.size() >= MaxLength(field.kind)) return true;
    const bool digit = character >= '0' && character <= '9';
    const bool letter = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
    if (field.kind == Kind::Code && !digit) return true;
    if (field.kind == Kind::Account && !digit && !letter) return true;
    field.text.push_back((char)character);
    return true;
}

// Corta con el GameServer y vuelve a la lista de servers.  La escena del login
// sigue siendo la misma (no se rearma: volvería a crear los barcos); sólo se
// repone el estado de la lista y, con ConnectServer, se la vuelve a pedir.
static void BackToServerList()
{
    CWsctlc_Close(reinterpret_cast<uintptr_t>(SocketClient));
    CurrentProtocolState = 0;
    LoginSubState = 0;
    DAT_083a7c18 = 0;
    DAT_005616a4 = 0x1e0;              // el panel de la cuenta, fuera de pantalla
    ServerSelectHi = (DWORD)-1;
    ServerSelectLo = (DWORD)-1;
    DAT_083a7c44 = 0;
    ServerListCount = 0;
    if (gNetwork.HasConnectServer()) {
        gNetwork.BeginConnectServerSession();
        CreateSocket(szServerIpAddress, (unsigned)g_ServerPort);
    }
}

void RenderLoginButtons(int dialogY)
{
    const DWORD color = m_dwTextColor;
    for (int i = 0; i < LoginButtons; i++) {
        const Ui::Rect r{ LoginButton[i].x, dialogY + LoginButton[i].y, LoginButton[i].width, LoginButton[i].height };
        const bool hover = !IsOpen() && r.Contains((int)MouseX, (int)MouseY);
        if (hover)
            GL_DrawTexture(HoverTexture, (float)r.x, (float)r.y, 70.0f, 19.0f, 0.0f, 0.0f, 0.546875f, 0.59375f, 1, 1);
        m_dwTextColor = hover ? 0xFF00FFFFu : 0xFFD2E6FFu;
        Centered(r.x, r.y + 5, Text(LoginButtonText[i]), r.width);
    }
    m_dwTextColor = color;
}

bool UpdateLogin(int dialogY, bool connected)
{
    const bool push = MouseLButtonPush != 0;
    if (!IsOpen()) {
        if (!push || !connected) return false;
        for (int i = 0; i < LoginButtons; i++) {
            const Ui::Rect r{ LoginButton[i].x, dialogY + LoginButton[i].y, LoginButton[i].width, LoginButton[i].height };
            if (!r.Contains((int)MouseX, (int)MouseY)) continue;
            MouseLButtonPush = 0;
            PlayBuffer(25, 0, 0);
            if (i == 3) { BackToServerList(); return true; }
            Open(i == 0 ? Mode::Register : (i == 1 ? Mode::Lost : Mode::Change), false);
            s_LastKeepAlive = 0;   // el primer latido sale ya
            return true;
        }
        return false;
    }
    // Se cortó la conexión con la ventana abierta: no hay a quién mandarle nada.
    if (!connected) { Close(); return false; }
    if (Platform::GetTimer().Ticks() - s_LastKeepAlive >= KeepAliveMs)
        SendAccount(Proto::ACCOUNT_OP_KEEP_ALIVE, 0, "", "", "", "");
    if (push) {
        const Layout l = MakeLayout();
        if (Ui::Rect{l.x, l.y, W(), l.height}.Contains((int)MouseX, (int)MouseY)) Click(l);
    }
    // El login no ve ni el click ni el Enter mientras la ventana está abierta.
    MouseLButtonPush = 0;
    MouseLButtonPop = 0;
    return true;
}

void UpdateMouse()
{
    if (!IsOpen() || !s_InGame) return;
    const bool push = MouseLButtonPush != 0;
    const Layout l = MakeLayout();
    if (!Ui::Rect{l.x, l.y, W(), l.height}.Contains((int)MouseX, (int)MouseY)) return;
    UIState::CaptureMouseForUI();
    MouseLButtonPush = 0;
    MouseLButtonPop = 0;
    if (push) Click(l);
}

void Render()
{
    if (!IsOpen()) return;
    const Layout l = MakeLayout();
    const int x = l.x, y = l.y;
    const DWORD color = m_dwTextColor, back = m_dwBackColor;
    HGDIOBJ font = gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BOLD));
    m_dwBackColor = 0;

    // El marco.
    Frame(l);
    m_dwTextColor = Ui::Skin::TitleColor;
    Centered(x, y + (LoginSkin() ? 9 : 6), Text(Title()), W());

    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));

    if (s_Mode == Mode::Prompt) {
        m_dwTextColor = 0xFFC8C8C8u;
        Centered(x, y + TitleHeight + 8, Text(ClientTextId::SecPrompt), W());
    }

    if (s_Mode == Mode::App) {
        m_dwTextColor = 0xFFFFFFFFu;
        Centered(x, y + TitleHeight + 8, Text(ClientTextId::AccScan), W());
        if (!s_QrReady && !s_Secret.empty()) BuildQr();
        const int qx = x + (W() - QrPixels) / 2, qy = y + l.qrY;
        Rect((float)qx, (float)qy, (float)QrPixels, (float)QrPixels, 1.0f, 1.0f, 1.0f, 1.0f);
        if (s_QrReady) {
            const float used = (float)(QrCode::Size + 2 * QrBorder) / 64.0f;
            Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
            GL_DrawTexture(-(int)s_QrTexture, (float)qx, (float)qy, (float)QrPixels, (float)QrPixels, 0.0f, 0.0f, used, used, 1, 1);
        }
        // El secreto en texto, para cargarlo a mano: cuatro grupos por línea.
        std::string line[2];
        for (size_t i = 0; i < s_Secret.size(); i++) {
            std::string& out = line[i / 16];
            if (i % 16 != 0 && i % 4 == 0) out.push_back(' ');
            out.push_back(s_Secret[i]);
        }
        m_dwTextColor = 0xFFFFFFFFu;
        Centered(x, qy + QrPixels + 5, line[0].c_str(), W());
        Centered(x, qy + QrPixels + 17, line[1].c_str(), W());
    }

    if (s_Mode == Mode::Done) {
        m_dwTextColor = 0xFF80FF80u;
        Centered(x, y + l.fieldsY + 6, s_Status != ClientTextId::Count ? Text(s_Status) : "", W());
    } else if (OnlyNotice()) {
        m_dwTextColor = 0xFFFFFFFFu;
        Centered(x, y + l.fieldsY + 6, Text(ClientTextId::AccAskAdmin), W());
    }

    // Los campos.
    for (int i = 0; i < (int)s_Fields.size(); i++) {
        const Field& field = s_Fields[(size_t)i];
        const int fy = FieldY(l, i);
        const bool focus = i == s_Focus;
        m_dwTextColor = 0xFFD2E6FFu;
        LeftText(x + FX(), fy, Text(field.label));
        FieldBox(x + FX(), fy + 12, focus);
        std::string shown = Hidden(field.kind) ? std::string(field.text.size(), '*') : field.text;
        if (focus && !s_Waiting && ((int)(WorldTime / 500.0) & 1) == 0) shown += "_";
        m_dwTextColor = 0xFFFFFFFFu;
        LeftText(x + FX() + 5, fy + 16, shown.c_str());
    }

    // Protección de la cuenta nueva.
    if (s_Mode == Mode::Register && OffersSecondary) {
        m_dwTextColor = 0xFFD2E6FFu;
        LeftText(x + FX(), y + l.protectionY, Text(ClientTextId::AccProtection));
        static const ClientTextId kText[3] = { ClientTextId::AccNone, ClientTextId::AccPassword, ClientTextId::AccApp };
        for (int i = 0; i < 3; i++) Button(ProtectionButton(l, i), Text(kText[i]), s_Protection == i);
    }

    // El estado del pedido.
    if (!OnlyNotice() && s_Status != ClientTextId::Count) {
        m_dwTextColor = s_StatusOk ? 0xFF80FF80u : 0xFF5050FFu;
        Centered(x, y + l.statusY, Text(s_Status), W());
    }

    if (OnlyNotice()) {
        Button(ActionButton(l, 0), Text(ClientTextId::AccOk));
    } else {
        Button(ActionButton(l, 0), Text(s_Mode == Mode::App ? ClientTextId::AccBack : ClientTextId::AccCancel));
        Button(ActionButton(l, 1), Text(ClientTextId::AccOk));
    }

    gFont.SelectFont(gFont.GetTextDC(), font);
    m_dwTextColor = color;
    m_dwBackColor = back;
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void OnAccountResult(const unsigned char* msg, int size)
{
    if (size < (int)sizeof(Proto::PMSG_ACCOUNT_SECURITY_SEND) || !IsOpen() || s_InGame) return;
    Proto::PMSG_ACCOUNT_SECURITY_SEND in;
    memcpy(&in, msg, sizeof(in));
    s_Waiting = false;

    if (in.result == Proto::ACCOUNT_RESULT_NEED_APP) {
        s_Secret.assign(in.appSecret, strnlen(in.appSecret, sizeof(in.appSecret)));
        s_Mode = Mode::App;
        s_Fields.clear();
        s_Focus = 0;
        s_Status = ClientTextId::Count;
        s_QrReady = false;
        BuildFields();
        return;
    }
    if (in.result != Proto::ACCOUNT_RESULT_OK) {
        SetStatus(ResultText(in.result));
        // Con el código de la app errado se puede volver a intentar; si se
        // acabaron los intentos hay que empezar el alta de nuevo.
        if (s_Mode == Mode::App && in.result != Proto::ACCOUNT_RESULT_WRONG_SECONDARY) {
            const ClientTextId status = s_Status;
            Cancel();
            SetStatus(status);
        } else if (s_Mode == Mode::App && !s_Fields.empty()) {
            s_Fields[0].text.clear();
        }
        return;
    }

    // Listo: queda el aviso, y la cuenta escrita en el login.
    const bool created = in.op == Proto::ACCOUNT_OP_REGISTER;
    s_Mode = Mode::Done;
    s_Fields.clear();
    SetStatus(created ? ClientTextId::AccCreated : ClientTextId::AccPasswordChanged, true);
    if (!s_Account.empty()) {
        Platform::TextFormatSecure(InputText[0], "%s", s_Account.c_str());
        InputLength[0] = (int)s_Account.size();
        InputText[1][0] = 0;
        InputLength[1] = 0;
        InputIndex = 1;
    }
}

void OnSecurityState(const unsigned char* msg, int size)
{
    if (size < (int)sizeof(Proto::PMSG_SECURITY_STATE_SEND)) return;
    Proto::PMSG_SECURITY_STATE_SEND in;
    memcpy(&in, msg, sizeof(in));

    switch (in.state) {
    case Proto::SECURITY_STATE_REQUIRED:
        if (s_Mode == Mode::Prompt) return;        // ya está pidiéndola
        s_PromptMode = in.mode;
        Open(Mode::Prompt, true);
        PlayBuffer(25, 0, 0);
        break;
    case Proto::SECURITY_STATE_UNLOCKED:
        if (s_Mode == Mode::Prompt) Close();
        UIChatLogWindow_AddText("", Text(ClientTextId::SecUnlocked), 1);
        break;
    case Proto::SECURITY_STATE_WRONG:
    case Proto::SECURITY_STATE_TOO_MANY:
        if (s_Mode != Mode::Prompt) return;
        s_Waiting = false;
        if (!s_Fields.empty()) s_Fields[0].text.clear();
        SetStatus(in.state == Proto::SECURITY_STATE_TOO_MANY ? ClientTextId::AccErrTries : ClientTextId::AccErrSecondary);
        break;
    default:
        break;
    }
}

} // namespace AccountWindow
