#pragma once
// UserSettings.h — preferencias del jugador, leídas de Config.ini.
//
// DESVIACION: el 0.97k sólo lee estas opciones del registro (clave
// SOFTWARE\Webzen\Mu\Config, que escribía el launcher oficial). Acá se leen de
// `Config.ini` en la carpeta del cliente, con las MISMAS secciones y claves que
// usaba el Main.dll de inyección, así sirve el Config.ini que ya tienen los
// testers. Cuando una clave no está, manda el registro (y si tampoco está, el
// default del binario).
//
//   [Window]  WindowMode=0|1   Borderless=0|1   Resolution=0..7 (tabla de abajo)
//   [Sound]   EnableSound=0|1  EnableMusic=0|1  SoundLevel=0..9  MusicLevel=0..9
//   [User]    Username=        (precarga el campo de usuario del login)
//   [Font]    FontName FontHeight FontBold FontItalic FontCharset FontWidth
//             FontUnderline FontQuality FontStrikeOut  (ver UserFontSettings)
//
//   [Language] LangSelection=Eng|Spn|Por  (Text/Dialog y textos del cliente)
//
//   [Antilag] DeleteShadows DeleteObjects DeleteFloor DeleteSkills
//             DeleteStaticEffects DeleteDynamicEffects DeleteWings
//             DeleteHealthBar DeleteInterface DeleteWeather DeleteGlow
//             (0|1, ver eAntilag)
//   [MiniMap] Alpha=3..10  ZoomLevel=0..6  (UI/MiniMap.cpp)
//   [Input]   ControlMode=0..3  WalkMode=0..2  LookSpeed=1..9
//   [Camera]  View=0..3  Zoom=40..170  (render/CameraView.h)

#include "stdafx.h"

// Índices de resolución del Config.ini del DLL (Enums.h / Window.cpp). Los
// cuatro primeros coinciden con los del registro del 0.97k; el 4 NO (en el
// registro es 1600x1200).
enum eUserResolution {
    RES_640x480 = 0,
    RES_800x600,
    RES_1024x768,
    RES_1280x1024,
    RES_1280x720,
    RES_1366x768,
    RES_1600x900,
    RES_1920x1080,
    RES_3440x1440,              // Pantalla ultrawide; conserva los índices anteriores.
    RES_1280x800,               // Steam Deck.
    RES_1920x1200,
    MAX_USER_RESOLUTION
};

// Valores del F1/04 del server (PMSG_SET_LANG_RECV, LANGUAGE_*).
enum eUserLanguage {
    USER_LANG_DEFAULT = -1,   // sin selección: archivos del 0.97k (Text.bmd)
    USER_LANG_ENGLISH = 0,
    USER_LANG_SPANISH,
    USER_LANG_PORTUGUESE,
    MAX_USER_LANGUAGE
};

// [Input] ControlMode, en el orden de UserOptionTable::kControlMode.
enum eControlMode {
    CONTROL_AUTO = 0,
    CONTROL_CLASSIC,   // mouse y teclado; el mando no se lee
    CONTROL_GAMEPAD,   // interfaz clásica + mando
    CONTROL_TOUCH,     // interfaz táctil de la página + mando (sólo web)
    MAX_CONTROL_MODE
};

// [Input] WalkMode, en el orden de UserOptionTable::kWalkMode.
enum eWalkMode {
    WALK_MOUSE_AND_KEYBOARD = 0,
    WALK_KEYBOARD,     // el click al piso no camina
    WALK_MOUSE,        // como el 0.97k: el teclado no camina ni ataca
    MAX_WALK_MODE
};

// DESVIACION (DLL OptionsMenu.cpp ApplyAntilagDefaults, WeaponView.cpp,
// HealthBar.cpp): el DLL apagaba funciones de render parcheando bytes; acá
// cada función consulta su opción.
enum eAntilag {
    ANTILAG_SHADOWS,          // BMD__RenderBodyShadow (0x00441F00)
    ANTILAG_OBJECTS,          // Terrain_Render (0x004FD800)
    ANTILAG_FLOOR,            // RenderTerrain (0x004F9AC0)
    ANTILAG_SKILLS,           // RenderJoints, RenderEffects, AddTerrainLight
    ANTILAG_STATIC_EFFECTS,   // RenderSprite (0x00479670)
    ANTILAG_DYNAMIC_EFFECTS,  // RenderParticles (0x00478C00)
    ANTILAG_WINGS,            // alas de RenderCharacter
    ANTILAG_HEALTH_BAR,       // barras de vida (UI/HealthBar.cpp)
    ANTILAG_INTERFACE,        // HUD, avisos y viewport 3D a pantalla completa
    // Propias (no estaban en el DLL; texto en ClientText):
    ANTILAG_WEATHER,          // RenderLeaves (0x0046CB70): hojas, lluvia, nieve
    ANTILAG_GLOW,             // brillo +N y del set completo
    MAX_ANTILAG
};

// Alto máximo de la fuente propia. En el navegador el canvas mide lo que la
// pantalla en píxeles reales (Retina, 4K) y con 25 la letra queda diminuta.
#ifdef __EMSCRIPTEN__
constexpr int MAX_FONT_HEIGHT = 60;
#else
constexpr int MAX_FONT_HEIGHT = 25;                // como el DLL
#endif

// Config.ini [Font], con los mismos defaults que el DLL (Font.cpp) para las
// claves que falten. `present` es false si la sección no trae la fuente:
// entonces CFont usa la del binario (Arial, alto según la resolución).
struct UserFontSettings {
    bool present      = false;
    char faceName[32] = "Verdana";
    int  height       = 13;                       // tope MAX_FONT_HEIGHT
    int  bold         = 0;
    int  italic       = 0;
    int  charset      = DEFAULT_CHARSET;
    int  width        = 0;
    int  underline    = 0;
    int  quality      = NONANTIALIASED_QUALITY;
    int  strikeOut    = 0;
};

// Backend de render pedido en [Window] RenderBackend. Se aplica al arrancar;
// si el ejecutable no trae WebGPU, o el dispositivo no se crea, queda OpenGL.
enum class RenderBackendPreference { OpenGL, Auto, D3D12, D3D11, Vulkan, Count };

class CUserSettings {
public:
    // Lee `iniPath`. Lo que no está queda en -1 (o vacío) y no se aplica.
    void Load(const char* iniPath);

    // -1 = la clave no está en Config.ini.
    int GetWindowMode()  const { return m_WindowMode; }
    int GetBorderless()  const { return m_Borderless; }
    int GetResolution()  const { return m_Resolution; }
    int GetFpsLimit() const { return m_FpsLimit; }
    bool GetRenderDecoupled() const { return m_RenderDecoupled; }
    bool GetVSync() const { return m_VSync; }
    // [Window] GraphicsValidation=1: Dawn valida cada comando también en
    // Release (para diagnosticar errores de render). Sólo se lee del archivo.
    bool GetGraphicsValidation() const { return m_GraphicsValidation; }
    RenderBackendPreference GetRenderBackend() const { return m_RenderBackend; }
    // La preferencia con la que arrancó el cliente (el backend en uso).
    RenderBackendPreference GetStartupRenderBackend() const { return m_StartupRenderBackend; }
    // Nombre para mostrar ("OpenGL", "DirectX 12"...).
    static const char* RenderBackendName(RenderBackendPreference preference);
    // DirectX sólo existe en Windows; en Linux WebGPU va sobre Vulkan.
    static bool IsRenderBackendAvailable(RenderBackendPreference preference);
    // Nombre en Config.ini ("opengl", "auto", "d3d12", "d3d11", "vulkan").
    static const char* RenderBackendKey(RenderBackendPreference preference);
    // Guarda la preferencia; se usa en el próximo arranque.
    void SetRenderBackend(RenderBackendPreference preference);
    // DESVIACION: calidad de texturas ([Window] TextureQuality): 0 original,
    // 1 mipmaps (se aplica al reiniciar), 2 mipmaps + bicúbico (en caliente).
    int GetTextureQuality() const { return m_TextureQuality; }
    int GetStartupTextureQuality() const { return m_StartupTextureQuality; }
    void SetTextureQuality(int level);
    // DESVIACION: nitidez de la imagen 3D ([Window] Sharpness): 0 apagada, 1-3.
    int GetSharpness() const { return m_Sharpness; }
    // Peso del realce por nivel: el máximo de AMD CAS equivale a 1.
    float SharpnessAmount() const { static const float amount[4] = { 0.0f, 0.5f, 0.75f, 1.0f }; return amount[m_Sharpness]; }
    void SetSharpness(int level);
    // DESVIACION: antialiasing de la imagen 3D ([Window] Antialiasing):
    // 0 apagado, 1 FXAA, 2 MSAA 4x, 3 MSAA 4x + FXAA. MSAA se aplica al reiniciar.
    int GetAntialiasingLevel() const { return m_Antialiasing; }
    bool GetAntialiasing() const { return m_Antialiasing == 1 || m_Antialiasing == 3; }   // FXAA
    int Multisample() const { return m_StartupAntialiasing >= 2 ? 4 : 0; }
    void SetAntialiasingLevel(int level);
    // DESVIACION: versiones -hd al lado de los archivos ([Window] HDTextures);
    // se aplica al reiniciar.
    bool GetHDTextures() const { return m_HDTextures; }
    void SetHDTextures(bool enabled);
    // DESVIACION: sombras proyectadas ([Window] Shadows): 0 apagadas (sombra
    // plana del original), 1 suaves, 2 fuertes. Se aplica en caliente.
    int GetShadows() const { return m_Shadows; }
    float ShadowStrength() const { static const float strength[3] = { 0.0f, 0.35f, 0.55f }; return strength[m_Shadows]; }
    void SetShadows(int level);
    // DESVIACION: iluminación mejorada (sólo WebGPU, en caliente; ver
    // render/LightingProfiles.h). [Window] DynamicLights: 0 apagadas, 1
    // conservadoras (la luz del 0.97k sigue mandando), 2 contrastadas.
    int GetDynamicLights() const { return m_DynamicLights; }
    void SetDynamicLights(int level);
    // DESVIACION: claridad del mapa ([Window] Brightness), en caliente: 0 como el
    // 0.97k; desde 1 los lados que no miran al sol se ven (render/BodyShading.h) y,
    // con WebGPU, la sombra plana es translúcida y lo oscuro se aclara.
    int GetBrightness() const { return m_Brightness; }
    float BrightnessGain() const { static const float gain[4] = { 1.0f, 1.6f, 2.1f, 2.8f }; return gain[m_Brightness]; }
    void SetBrightness(int level);
    // [Window] Bloom: 0 apagado, 1 suave, 2 fuerte.
    int GetBloom() const { return m_Bloom; }
    float BloomAmount() const { static const float amount[3] = { 0.0f, 0.35f, 0.65f }; return amount[m_Bloom]; }
    void SetBloom(int level);
    // [Window] Sky: cielo en los mapas abiertos, si se ve el horizonte (Camera3D.h).
    bool GetSky() const { return m_Sky; }
    void SetSky(bool enabled);
    // [Window] MountAsPet: en zona segura la montura sigue al personaje como
    // un pet chico en vez de quedar debajo de él.
    bool GetMountAsPet() const { return m_MountAsPet; }
    void SetMountAsPet(bool enabled);
    // DESVIACION: [Input] ControlMode (ver eControlMode).  Se aplica en
    // caliente: el mando se habilita o no al cambiarlo, y en el navegador la
    // página pasa entre la interfaz táctil y la clásica (WebPage::Tick).
    int GetControlMode() const { return m_ControlMode; }
    void SetControlMode(int mode);
    // El modo que vale ahora: resuelve el automático y descarta el táctil fuera
    // del navegador.  Nunca devuelve CONTROL_AUTO.
    int GetEffectiveControlMode() const;
    // DESVIACION: caminar y atacar con el teclado (ver eWalkMode y
    // game/core/KeyboardControls.h).
    int GetWalkMode() const { return m_WalkMode; }
    void SetWalkMode(int mode);
    // DESVIACION: velocidad con que gira la cámara, 1..9.
    int GetLookSpeed() const { return m_LookSpeed; }
    void SetLookSpeed(int speed);
    // Cada aviso de los controles nuevos se muestra una sola vez (el último mostrado).
    int GetControlsNotice() const { return m_ControlsNotice; }
    void SetControlsNotice(int version);
    // DESVIACION: vista de la cámara y distancia en porcentaje de la normal
    // (render/CameraView.h).  La cambia gCamera3D.
    int GetCameraView() const { return m_CameraView; }
    int GetCameraZoom() const { return m_CameraZoom; }
    void SetCamera(int view, int zoom);
    // [Window] Underwater: efectos bajo el agua en Atlans. 0 apagados, 1 sin
    // ondulación de la imagen (a algunos marea), 2 completos.
    int GetUnderwater() const { return m_Underwater; }
    void SetUnderwater(int level);
    // [Window] WorldWater: agua mejorada de los mapas y del login (WebGPU). 0 =
    // el mar original del 0.97k.
    bool GetWorldWater() const { return m_WorldWater; }
    void SetWorldWater(bool enabled);
    // DESVIACION: distancia de dibujado ([Window] DrawDistance): cuando se ve el
    // horizonte (Camera3D.h) multiplica el alcance: hasta dónde llegan el terreno y
    // los objetos del mapa.  Con la cámara de siempre no se aplica.
    int GetDrawDistance() const { return m_DrawDistance; }
    float DrawDistanceScale() const { static const float scale[4] = { 1.0f, 1.3f, 1.6f, 2.0f }; return scale[m_DrawDistance]; }
    void SetDrawDistance(int level);
    // true si alguna opción guardada se aplica recién al reiniciar.
    bool RestartPending() const;
    int GetEnableSound() const { return m_EnableSound; }
    int GetEnableMusic() const { return m_EnableMusic; }
    int GetSoundLevel()  const { return m_SoundLevel; }
    int GetMusicLevel()  const { return m_MusicLevel; }
    bool GetDeleteHealthBar() const { return m_Antilag[ANTILAG_HEALTH_BAR]; }
    bool GetAntilag(eAntilag option) const { return m_Antilag[option]; }
    void SetAntilag(eAntilag option, bool enabled);
    // DESVIACION (DLL OptionsMenu PVPWithoutControl): atacar jugadores sin
    // Ctrl.  Como en el DLL no se guarda: vale hasta cerrar el cliente.
    bool GetPvPWithoutControl() const { return m_PvPWithoutControl; }
    void SetPvPWithoutControl(bool enabled) { m_PvPWithoutControl = enabled; }
    const char* GetUsername() const { return m_Username; }
    int GetLanguage() const { return m_Language; }
    // DESVIACION (Fase 4, Config.ini [Font] TextShadow / TextOutline): sombra
    // de 1 px abajo y a la derecha, o contorno de 1 px, en negro.  Sólo en los
    // renderers de texto propios (SDL); la GDI no los tiene.
    bool GetTextShadow() const { return m_TextShadow; }
    bool GetTextOutline() const { return m_TextOutline; }
    // DESVIACION (Fase 4, Config.ini [Font] ColorEmoji, por defecto 1): los
    // emoji se dibujan en color con la fuente de emoji del sistema.
    bool GetColorEmoji() const { return m_ColorEmoji; }
    // Desde el menú de opciones: se guardan en [Font] junto con el resto.
    void SetTextEffects(bool shadow, bool outline, bool colorEmoji);
    // "Eng", "Spn" o "Por"; nullptr para USER_LANG_DEFAULT.
    static const char* GetLanguageSuffix(int language);
    const UserFontSettings& GetFont() const { return m_Font; }

    // Cambios desde el menú de opciones: actualizan el valor y lo escriben en
    // el mismo Config.ini que se leyó.
    void SetLanguage(int language);
    void SetSoundLevel(int level);
    void SetMusicLevel(int level);
    void SetWindow(bool windowMode, bool borderless, int resolution);
    bool SetPresentation(bool decoupled, bool vsync, int fpsLimit);
    int  GetMiniMapAlpha() const { return m_MiniMapAlpha; }
    int  GetMiniMapZoom()  const { return m_MiniMapZoom; }
    void SetMiniMap(int alpha, int zoom);
    // Escribe toda la sección [Font] y la marca presente.
    void SetFont(const UserFontSettings& font);
    // Borra [Font]: vuelve la fuente del binario (Arial según la resolución).
    void ResetFont();
    // Índice de la tabla para un tamaño, o -1 si no está.
    static int FindResolution(DWORD width, DWORD height);
    void SaveInt(const char* section, const char* key, int value) const;

    // Ancho y alto de un índice de resolución; false si el índice no existe.
    static bool GetResolutionSize(int index, DWORD* width, DWORD* height);

private:
    int  m_WindowMode  = -1;
    int  m_Borderless  = -1;
    int  m_Resolution  = -1;
    // DESVIACION: preferencias de presentación; simulación siempre a 25 Hz.
    bool m_RenderDecoupled = true;
    int  m_FpsLimit = 60;
    bool m_VSync = false;
    bool m_GraphicsValidation = false;
    RenderBackendPreference m_RenderBackend = RenderBackendPreference::OpenGL;
    RenderBackendPreference m_StartupRenderBackend = RenderBackendPreference::OpenGL;
    int m_TextureQuality = 0, m_StartupTextureQuality = 0;
    int m_Sharpness = 0;
    int m_Antialiasing = 0, m_StartupAntialiasing = 0;
    bool m_HDTextures = false, m_StartupHDTextures = false;
    int m_Shadows = 0;
    int m_DynamicLights = 1;
    int m_Brightness = 1;
    int m_Bloom = 1;
    bool m_Sky = true;
    bool m_MountAsPet = true;
    int m_ControlMode = 0;
    int m_WalkMode = WALK_MOUSE_AND_KEYBOARD;
    int m_LookSpeed = 5;
    int m_ControlsNotice = 0;
    int m_CameraView = 0, m_CameraZoom = 100;
    int m_Underwater = 2;
    bool m_WorldWater = true;
    int m_DrawDistance = 0;
    int  m_EnableSound = -1;
    int  m_EnableMusic = -1;
    int  m_SoundLevel  = -1;
    int  m_MusicLevel  = -1;
    bool m_Antilag[MAX_ANTILAG] = {};
    bool m_PvPWithoutControl = false;
    int  m_Language = USER_LANG_DEFAULT;
    // En el navegador la sombra viene prendida: la letra va suavizada y a la
    // resolución de la pantalla, y sin ella se pierde sobre fondos claros.
#ifdef __EMSCRIPTEN__
    static constexpr bool DefaultTextShadow = true;
#else
    static constexpr bool DefaultTextShadow = false;
#endif
    bool m_TextShadow = DefaultTextShadow;
    bool m_TextOutline = false;
    bool m_ColorEmoji = true;
    int  m_MiniMapAlpha = 10;   // defaults del DLL
    int  m_MiniMapZoom  = 0;
    char m_IniPath[MAX_PATH] = {};
    char m_Username[11] = {};
    UserFontSettings m_Font;
};

extern CUserSettings gUserSettings;
