#pragma once

// Tabla de las opciones de Config.ini que comparten el cliente
// (app/config/UserSettings) y el launcher (src/launcher, pestañas de opciones).
//
// Sección, clave, rango y valor por defecto viven sólo acá: los dos lados leen
// y validan con la misma tabla, así no pueden divergir.  Sin dependencias (el
// launcher no incluye el stdafx del cliente).

namespace UserOptionTable {

// Opción entera.  Un valor guardado fuera de [min, max] se ignora y vale def.
struct IntOption
{
	const char* section;
	const char* key;
	int min;
	int max;
	int def;
};

// [Window]
// WindowMode, Borderless y Resolution: si faltan manda el registro del 0.97k;
// def es lo que muestra el launcher (la plantilla Config.ini los trae).
constexpr IntOption kWindowMode{ "Window", "WindowMode", 0, 1, 1 };
constexpr IntOption kBorderless{ "Window", "Borderless", 0, 1, 0 };
constexpr IntOption kRenderDecoupled{ "Window", "RenderDecoupled", 0, 1, 1 };
constexpr IntOption kVSync{ "Window", "VSync", 0, 1, 0 };
constexpr IntOption kGraphicsValidation{ "Window", "GraphicsValidation", 0, 1, 0 };
constexpr IntOption kTextureQuality{ "Window", "TextureQuality", 0, 2, 0 };
constexpr IntOption kSharpness{ "Window", "Sharpness", 0, 3, 0 };
constexpr IntOption kAntialiasing{ "Window", "Antialiasing", 0, 3, 0 };
constexpr IntOption kHDTextures{ "Window", "HDTextures", 0, 1, 0 };
constexpr IntOption kShadows{ "Window", "Shadows", 0, 2, 0 };
constexpr IntOption kDynamicLights{ "Window", "DynamicLights", 0, 2, 1 };
// Claridad del mapa: 0 como el 0.97k, 1 a 3 cada vez más claro.
constexpr IntOption kBrightness{ "Window", "Brightness", 0, 3, 1 };
constexpr IntOption kBloom{ "Window", "Bloom", 0, 2, 1 };
constexpr IntOption kSky{ "Window", "Sky", 0, 1, 1 };
constexpr IntOption kUnderwater{ "Window", "Underwater", 0, 2, 2 };
constexpr IntOption kWorldWater{ "Window", "WorldWater", 0, 1, 1 };
// Monturas (Uniria, Dinorant y las del catálogo) como pet chico en zona segura.
constexpr IntOption kMountAsPet{ "Window", "MountAsPet", 0, 1, 1 };
constexpr IntOption kDrawDistance{ "Window", "DrawDistance", 0, 3, 0 };
// 0: sin límite.
constexpr IntOption kFpsLimit{ "Window", "FpsLimit", 0, 2147483647, 60 };

// [Sound]: si faltan EnableSound/EnableMusic o los niveles, manda el registro.
constexpr IntOption kEnableSound{ "Sound", "EnableSound", 0, 1, 1 };
constexpr IntOption kEnableMusic{ "Sound", "EnableMusic", 0, 1, 1 };
constexpr IntOption kSoundLevel{ "Sound", "SoundLevel", 0, 9, 8 };
constexpr IntOption kMusicLevel{ "Sound", "MusicLevel", 0, 9, 6 };

// [Input] ControlMode: 0 automático (táctil si la página web detectó pantalla
// táctil; si no, mouse y teclado con el mando habilitado), 1 clásico (mouse y
// teclado, el mando no se lee), 2 joystick (interfaz clásica + mando), 3
// táctil (interfaz táctil de la página + mando; sólo en el cliente web).
constexpr IntOption kControlMode{ "Input", "ControlMode", 0, 3, 0 };
// [Input] WalkMode: 0 mouse y teclado (WASD), 1 sólo teclado (el click al piso no
// camina), 2 sólo mouse, como el 0.97k.
constexpr IntOption kWalkMode{ "Input", "WalkMode", 0, 2, 0 };
// El último aviso de los controles nuevos que se mostró en el chat (KeyboardControls): 1,
// WASD; 2, las flechas giran la cámara; 3, el paseo.  El máximo es el último que hay.
constexpr IntOption kControlsNotice{ "Input", "ControlsNotice", 0, 3, 0 };

// [Input] LookSpeed: cuánto gira la cámara con el mouse y con las flechas.
constexpr IntOption kLookSpeed{ "Input", "LookSpeed", 1, 9, 5 };

// [Camera] View: 0 normal (la del 0.97k), 1 cerca, 2 lejos, 3 primera persona (sin
// interfaz táctil).  Zoom: distancia en porcentaje de la normal; si no corresponde a
// View manda View.
constexpr IntOption kCameraView{ "Camera", "View", 0, 3, 0 };
constexpr IntOption kCameraZoom{ "Camera", "Zoom", 40, 170, 100 };

// [MiniMap] (defaults del DLL)
constexpr IntOption kMiniMapAlpha{ "MiniMap", "Alpha", 3, 10, 10 };
constexpr IntOption kMiniMapZoom{ "MiniMap", "ZoomLevel", 0, 6, 0 };

// [Font] efectos (valen con cualquier fuente).
constexpr IntOption kTextShadow{ "Font", "TextShadow", 0, 1, 0 };
constexpr IntOption kTextOutline{ "Font", "TextOutline", 0, 1, 0 };
constexpr IntOption kColorEmoji{ "Font", "ColorEmoji", 0, 1, 1 };

// [Window] Resolution: índice en esta tabla.  Los cuatro primeros coinciden con
// los del registro del 0.97k; el 4 no (ahí era 1600x1200).  Misma tabla que
// CWindow::iResolutionValues del DLL, más 3440x1440, 1280x800 (Steam Deck) y
// 1920x1200 al final, para no mover los índices guardados.
struct Resolution
{
	unsigned width;
	unsigned height;
};
constexpr Resolution kResolutions[] = {
	{ 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 1024 },
	{ 1280, 720 }, { 1366, 768 }, { 1600, 900 }, { 1920, 1080 },
	{ 3440, 1440 }, { 1280, 800 }, { 1920, 1200 },
};
constexpr int kResolutionCount = static_cast<int>(sizeof(kResolutions) / sizeof(kResolutions[0]));
constexpr IntOption kResolution{ "Window", "Resolution", 0, kResolutionCount - 1, 3 };

// [Window] RenderBackend: nombre guardado, en el orden de RenderBackendPreference.
constexpr const char* kRenderBackendKeys[] = { "opengl", "auto", "d3d12", "d3d11", "vulkan" };
constexpr const char* kRenderBackendNames[] = { "OpenGL", "WebGPU", "DirectX 12", "DirectX 11", "Vulkan" };
constexpr int kRenderBackendCount = 5;

// [Language] LangSelection, en el orden de eUserLanguage.
constexpr const char* kLanguageSuffixes[] = { "Eng", "Spn", "Por" };
constexpr int kLanguageCount = 3;

// [Antilag], en el orden de eAntilag.  0|1, por defecto 0.
constexpr const char* kAntilagKeys[] = {
	"DeleteShadows", "DeleteObjects", "DeleteFloor", "DeleteSkills",
	"DeleteStaticEffects", "DeleteDynamicEffects", "DeleteWings",
	"DeleteHealthBar", "DeleteInterface", "DeleteWeather", "DeleteGlow",
};
constexpr int kAntilagCount = static_cast<int>(sizeof(kAntilagKeys) / sizeof(kAntilagKeys[0]));

constexpr bool InRange(const IntOption& o, int v) { return v >= o.min && v <= o.max; }

} // namespace UserOptionTable
