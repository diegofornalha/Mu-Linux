#include "stdafx.h"
#include "platform/Text.h"
#include "platform/IFileSystem.h"
#include "assets/text/ClientText.h"
#include "app/config/UserSettings.h"
#include "render/text/TextCore.h"
#include <string>

extern "C" void DbgLogPublic(const char* msg);

CClientText gClientText;
namespace {
// Cadenas UTF-8. Los literales se cortan después de los escapes hexadecimales
// para que la letra siguiente no se lea como parte del mismo byte.
const char* const English[] = {
    "%.10s || %s: %u || PING: %s || FPS: %.0f",
    "Success rate: pending",
    "Cost: pending",
    "Events",
    "Waiting for event information",
    "No scheduled events",
    "Disabled",
    "Open now",
    "In progress",
    "%lu days",
    "Teleport Window",
    "Map",
    "VIP",
    "Waiting for move information",
    "No destinations",
    "< Previous",
    "Next >",
    "Default",
    "Delete Weather",
    "Delete Glow",
    "World",
    "Effects",
    "Interface",
    "Windowed",
    "Full screen",
    "Borderless",
    "Bold",
    "Italic",
    "Smooth text", "Text shadow", "Text outline", "Color emoji",
    "FPS: %.0f",
    "Free render", "VSync", "FPS: %d", "FPS: unlimited", "VSync unavailable",
    "Gate to %s",
    "Zoom: %d",
    "Alpha: %d%%",
    "Reconnecting...",
    "Logging in...",
    "Waiting character list...",
    "Waiting character info...",
    "Could not initialize OpenGL 3.3 core. Check the graphics driver.",
    "Starts in %s",
    "Render: %s",
    "Applies on restart",
    "Textures: %s",
    "Sharpness: %s",
    "Antialiasing: %s",
    "Advanced",
    "Graphics",
    "HD textures",
    "Shadows: %s",
    "Depth fog",
    "Draw distance: %s",
    "Time left: %s", "Cast by: %s", "Damage +%d", "Defense +%d",
    "Damage taken -%d%%", "Max HP +%d%%",
    "%s: %d of %d alive",
    "Movement rejected by the server",
    "Attack too fast",
    "Skills cannot be used right now",
    "Skills cannot be used in a safe zone",
    "You do not have that skill",
    "The skill is not ready yet",
    "Your class cannot use that skill",
    "Skill rejected by the server",
    "Triple Shot needs a bow and arrows",
    "Too far to drop the item there",
    "No NPC is attending you",
    "The NPC is too far away",
    "That NPC does not repair",
    "Trade canceled: too far apart",
    "Open the shop to repair",
    "This server could not prove its identity. The connection was closed.",
    "Increase life gained when killing monsters +%d%% of max life",
    "Increase mana gained when killing monsters +%d%% of max mana",
    "Increase maximum AG +%d%%",
    "Attack power and magic power increased by %d%%",
    "Lighting",
    "Dynamic lights: %s",
    "Soft",
    "Contrasted",
    "Bloom: %s",
    "Sky (F10)",
    "Underwater: %s",
    "No wobble",
    "Improved water",
    "This server is played from the launcher, and it was not found in the game folder. Download it from the server website.",
    "MU-Guard protection is not active. Close the game and open it again.",
    "Mounts as pets in safe zones",
    "The server data did not arrive complete. Open the game and try again.",
    "Controls: %s",
    "Auto",
    "Classic",
    "Gamepad",
    "Touch",
    "Recipes",
    "No recipes",
    "Put the dyed item alone in the chaos box",
    "Set: def. rate +%d%%",
    "def. +%d%%",
    "Skins",
    "You unlocked the %s set +%d in skins",
    "You unlocked the %s color of the %s set in skins",
    "You unlocked the %s skin",
    "Code redeemed",
    "That code does not exist",
    "You already redeemed that code",
    "Try again in a moment",
    "None",
    "Sets",
    "Wings",
    "Redeem",
    "Skin code:",
    "No color",
    "Pets",
    "Weapons",
    "Excellent",
    "Normal",
    "Register",
    "Lost password",
    "Change password",
    "New account",
    "Account",
    "Password",
    "Password again",
    "Current password",
    "New password",
    "New password again",
    "Protection",
    "None",
    "App",
    "Secondary password (4 to 10)",
    "Secondary password or app code",
    "Authenticator",
    "Scan it with an authenticator app",
    "The app's code (6 digits)",
    "OK",
    "Cancel",
    "Back",
    "Please wait...",
    "Account created. You can log in now.",
    "Password changed.",
    "That account already exists",
    "Check the fields: letters and numbers only",
    "Too many accounts created from here today",
    "Wrong secondary password or code",
    "Wrong account or password",
    "That account has no secondary password",
    "That account does not exist",
    "Too many attempts. Try again later.",
    "This server takes no new accounts in game",
    "Could not complete the request",
    "The passwords do not match",
    "Account 4-10, password 6-10 characters",
    "The secondary needs 4 to 10 characters",
    "Secondary password",
    "Enter it to unlock this action",
    "Unlocked until you log out",
    "Duel",
    "%s challenges you to a duel",
    "Accept",
    "Decline",
    "Choose the mode",
    "Bet",
    "Points",
    "Practice",
    "Bet: each stakes items or zen; winner takes all",
    "Points: the winner earns 2 ranking points",
    "Practice: nothing is won or lost",
    "Different picks = Points; any Practice = Practice",
    "Waiting for %s...",
    "Mode: %s",
    "Place your bet and press OK",
    "Preparation: %s",
    "The duel starts in %d",
    "Fight!",
    "You won the duel",
    "You lost the duel",
    "Duel cancelled: no activity",
    "Duel cancelled: connection lost",
    "Duel cancelled: time is over",
    "Duel cancelled: a player left",
    "Duel cancelled: the bet was not completed",
    "The duel was declined",
    "You need level %d to duel",
    "That player is below level %d",
    "You cannot duel right now",
    "That player is busy",
    "You cannot duel here",
    "Point at a player and type /duel",
    "Both players must bet something",
    "Someone has no room for the other's bet",
    "Duel request sent",
    "Leave",
    "Duel Arena",
    "Change server"
};
constexpr size_t Count = (size_t)ClientTextId::Count;
static_assert(sizeof(English) / sizeof(English[0]) == Count, "Faltan textos en inglés");

// Textos del server, por id.  Vacío = no hay: se usa el inglés.
std::string s_ServerText[Count];

// Antes de conectar todavía no hay tabla del server. Las opciones deben
// respetar el idioma guardado también en esa pantalla.
const char* MenuFallback(ClientTextId id, int language)
{
    struct Entry { ClientTextId id; const char* spanish; const char* portuguese; };
    static const Entry entries[] = {
        { ClientTextId::AccRegister, "Registrar", "Registrar" },
        { ClientTextId::AccLostPassword, "Olvidé la clave", "Esqueci a senha" },
        { ClientTextId::AccChangePassword, "Cambiar clave", "Mudar senha" },
        { ClientTextId::AccServerList, "Cambiar server", "Trocar servidor" },
        { ClientTextId::AccNewAccount, "Cuenta nueva", "Conta nova" },
        { ClientTextId::AccAccount, "Cuenta", "Conta" },
        { ClientTextId::AccPassword, "Contraseña", "Senha" },
        { ClientTextId::AccPasswordAgain, "Repetir contraseña", "Repetir senha" },
        { ClientTextId::AccCurrentPassword, "Contraseña actual", "Senha atual" },
        { ClientTextId::AccNewPassword, "Contraseña nueva", "Senha nova" },
        { ClientTextId::AccNewPasswordAgain, "Repetir contraseña nueva", "Repetir senha nova" },
        { ClientTextId::AccProtection, "Protección", "Proteção" },
        { ClientTextId::AccNone, "Ninguna", "Nenhuma" },
        { ClientTextId::AccApp, "App", "App" },
        { ClientTextId::AccSecondary, "Contraseña secundaria (4 a 10)", "Senha secundária (4 a 10)" },
        { ClientTextId::AccSecondaryOrCode, "Secundaria o código de la app", "Secundária ou código do app" },
        { ClientTextId::AccAuthenticator, "Autenticador", "Autenticador" },
        { ClientTextId::AccScan, "Escanealo con una app autenticadora", "Escaneie com um app autenticador" },
        { ClientTextId::AccAppCode, "Código de la app (6 dígitos)", "Código do app (6 dígitos)" },
        { ClientTextId::AccOk, "OK", "OK" },
        { ClientTextId::AccCancel, "Cancelar", "Cancelar" },
        { ClientTextId::AccBack, "Volver", "Voltar" },
        { ClientTextId::AccWait, "Esperá un momento...", "Aguarde..." },
        { ClientTextId::AccCreated, "Cuenta creada. Ya podés entrar.", "Conta criada. Já pode entrar." },
        { ClientTextId::AccPasswordChanged, "Contraseña cambiada.", "Senha alterada." },
        { ClientTextId::AccErrExists, "Esa cuenta ya existe", "Essa conta já existe" },
        { ClientTextId::AccErrSyntax, "Revisá los campos: sólo letras y números", "Confira os campos: só letras e números" },
        { ClientTextId::AccErrIpLimit, "Demasiadas cuentas creadas desde acá hoy", "Muitas contas criadas daqui hoje" },
        { ClientTextId::AccErrSecondary, "Secundaria o código incorrecto", "Secundária ou código incorreto" },
        { ClientTextId::AccErrPassword, "Cuenta o contraseña incorrecta", "Conta ou senha incorreta" },
        { ClientTextId::AccErrNoSecondary, "Esa cuenta no tiene secundaria", "Essa conta não tem secundária" },
        { ClientTextId::AccErrNoAccount, "Esa cuenta no existe", "Essa conta não existe" },
        { ClientTextId::AccErrTries, "Demasiados intentos. Probá más tarde.", "Muitas tentativas. Tente mais tarde." },
        { ClientTextId::AccErrDisabled, "Este server no acepta altas desde el juego", "Este servidor não aceita contas pelo jogo" },
        { ClientTextId::AccErrGeneric, "No se pudo completar el pedido", "Não foi possível concluir o pedido" },
        { ClientTextId::AccErrMismatch, "Las contraseñas no coinciden", "As senhas não coincidem" },
        { ClientTextId::AccErrLength, "Cuenta de 4 a 10, contraseña de 6 a 10", "Conta de 4 a 10, senha de 6 a 10" },
        { ClientTextId::AccErrSecondaryLength, "La secundaria lleva de 4 a 10 caracteres", "A secundária tem de 4 a 10 caracteres" },
        { ClientTextId::SecTitle, "Contraseña secundaria", "Senha secundária" },
        { ClientTextId::SecPrompt, "Escribila para desbloquear esta acción", "Digite para liberar esta ação" },
        { ClientTextId::SecUnlocked, "Desbloqueado hasta que salgas", "Liberado até você sair" },
        { ClientTextId::DuelTitle, "Duelo", "Duelo" },
        { ClientTextId::DuelRequest, "%s te reta a un duelo", "%s desafia você para um duelo" },
        { ClientTextId::DuelAccept, "Aceptar", "Aceitar" },
        { ClientTextId::DuelDecline, "Rechazar", "Recusar" },
        { ClientTextId::DuelChoose, "Elegí el modo", "Escolha o modo" },
        { ClientTextId::DuelBet, "Apuesta", "Aposta" },
        { ClientTextId::DuelPoints, "Puntos", "Pontos" },
        { ClientTextId::DuelPractice, "Práctica", "Prática" },
        { ClientTextId::DuelBetHelp, "Apuesta: cada uno deja ítems o zen; gana todo", "Aposta: cada um deixa itens ou zen; leva tudo" },
        { ClientTextId::DuelPointsHelp, "Puntos: el ganador suma 2 puntos de ranking", "Pontos: o vencedor ganha 2 pontos de ranking" },
        { ClientTextId::DuelPracticeHelp, "Práctica: no se gana ni se pierde nada", "Prática: nada se ganha nem se perde" },
        { ClientTextId::DuelRuleHelp, "Distinto = Puntos; si uno elige Práctica, Práctica", "Diferente = Pontos; com uma Prática, Prática" },
        { ClientTextId::DuelWaiting, "Esperando a %s...", "Esperando %s..." },
        { ClientTextId::DuelModeIs, "Modo: %s", "Modo: %s" },
        { ClientTextId::DuelBetHint, "Dejá tu apuesta y dale OK", "Coloque sua aposta e aperte OK" },
        { ClientTextId::DuelPrepTime, "Preparación: %s", "Preparação: %s" },
        { ClientTextId::DuelStartsIn, "El duelo empieza en %d", "O duelo começa em %d" },
        { ClientTextId::DuelFight, "¡A pelear!", "Lutem!" },
        { ClientTextId::DuelWon, "Ganaste el duelo", "Você venceu o duelo" },
        { ClientTextId::DuelLost, "Perdiste el duelo", "Você perdeu o duelo" },
        { ClientTextId::DuelCancelIdle, "Duelo cancelado: sin actividad", "Duelo cancelado: sem atividade" },
        { ClientTextId::DuelCancelDisconnect, "Duelo cancelado: se cortó la conexión", "Duelo cancelado: conexão perdida" },
        { ClientTextId::DuelCancelTimeout, "Duelo cancelado: se acabó el tiempo", "Duelo cancelado: o tempo acabou" },
        { ClientTextId::DuelCancelLeft, "Duelo cancelado: un jugador se fue", "Duelo cancelado: um jogador saiu" },
        { ClientTextId::DuelCancelBet, "Duelo cancelado: la apuesta no se completó", "Duelo cancelado: a aposta não foi concluída" },
        { ClientTextId::DuelDeclined, "No aceptaron el duelo", "O duelo foi recusado" },
        { ClientTextId::DuelErrLevel, "Necesitás nivel %d para un duelo", "Você precisa de nível %d para duelar" },
        { ClientTextId::DuelErrTargetLevel, "Ese jugador no llega a nivel %d", "Esse jogador não tem nível %d" },
        { ClientTextId::DuelErrBusy, "Ahora no podés retar a duelo", "Você não pode duelar agora" },
        { ClientTextId::DuelErrTargetBusy, "Ese jugador está ocupado", "Esse jogador está ocupado" },
        { ClientTextId::DuelErrPlace, "Acá no se puede retar a duelo", "Não é possível duelar aqui" },
        { ClientTextId::DuelErrNoTarget, "Apuntá a un jugador y escribí /duel", "Aponte para um jogador e digite /duel" },
        { ClientTextId::DuelErrStake, "Los dos tienen que apostar algo", "Os dois precisam apostar algo" },
        { ClientTextId::DuelErrSpace, "A alguno no le entra la apuesta del otro", "Alguém não tem espaço para a aposta" },
        { ClientTextId::DuelRequestSent, "Reto enviado", "Desafio enviado" },
        { ClientTextId::DuelLeave, "Abandonar", "Abandonar" },
        { ClientTextId::MapDuelArena, "Arena de duelos", "Arena de duelos" },
        { ClientTextId::LanguageDefault, "Predeterminado", "Padr\xC3\xA3" "o" },
        { ClientTextId::ScreenWindowed, "Ventana", "Janela" },
        { ClientTextId::ScreenFullscreen, "Pantalla completa", "Tela cheia" },
        { ClientTextId::ScreenBorderless, "Sin bordes", "Sem bordas" },
        { ClientTextId::RenderDecoupled, "Render libre", "Render livre" },
        { ClientTextId::RenderVSync, "VSync", "VSync" },
        { ClientTextId::RenderBackend, "Render: %s", "Render: %s" },
        { ClientTextId::TextureQuality, "Texturas: %s", "Texturas: %s" },
        { ClientTextId::Sharpness, "Nitidez: %s", "Nitidez: %s" },
        { ClientTextId::Antialiasing, "Antialiasing: %s", "Antialiasing: %s" },
        { ClientTextId::OptionsAdvanced, "Avanzado", "Avançado" },
        { ClientTextId::OptionsGraphics, "Gráficos", "Gráficos" },
        { ClientTextId::HDTextures, "Texturas HD", "Texturas HD" },
        { ClientTextId::Shadows, "Sombras: %s", "Sombras: %s" },
        { ClientTextId::DepthFog, "Niebla de profundidad", "N\xC3\xA9voa de profundidade" },
        { ClientTextId::DrawDistance, "Distancia: %s", "Dist\xC3\xA2ncia: %s" },
        { ClientTextId::OptionsLighting, "Iluminaci\xC3\xB3n", "Ilumina\xC3\xA7\xC3\xA3o" },
        { ClientTextId::DynamicLights, "Luces din\xC3\xA1micas: %s", "Luzes din\xC3\xA2micas: %s" },
        { ClientTextId::LightsConservative, "Suaves", "Suaves" },
        { ClientTextId::LightsContrast, "Contrastadas", "Contrastadas" },
        { ClientTextId::Bloom, "Resplandor: %s", "Brilho: %s" },
        { ClientTextId::Sky, "Cielo (F10)", "C\xC3\xA9u (F10)" },
        { ClientTextId::Underwater, "Bajo el agua: %s", "Debaixo d'\xC3\xA1gua: %s" },
        { ClientTextId::UnderwaterNoWobble, "Sin ondulaci\xC3\xB3n", "Sem ondula\xC3\xA7\xC3\xA3o" },
        { ClientTextId::WorldWater, "Agua mejorada", "\xC3\x81gua melhorada" },
        { ClientTextId::MountAsPet, "Monturas como pet en zona segura", "Montarias como pet na zona segura" },
        { ClientTextId::BuffTimeLeft, "Tiempo restante: %s", "Tempo restante: %s" },
        { ClientTextId::BuffCaster, "Lanzado por: %s", "Lan\xC3\xA7" "ado por: %s" },
        { ClientTextId::BuffDamage, "Da\xC3\xB1" "o +%d", "Dano +%d" },
        { ClientTextId::BuffDefense, "Defensa +%d", "Defesa +%d" },
        { ClientTextId::BuffDamageReduction, "Da\xC3\xB1" "o recibido -%d%%", "Dano recebido -%d%%" },
        { ClientTextId::BuffMaxLife, "Vida m\xC3\xA1" "xima +%d%%", "Vida m\xC3\xA1" "xima +%d%%" },
        { ClientTextId::InvasionAlive, "%s: %d de %d vivos", "%s: %d de %d vivos" },
        { ClientTextId::RenderBackendRestart, "Se aplica al reiniciar", "Aplica ao reiniciar" },
        { ClientTextId::RenderFps, "FPS: %d", "FPS: %d" },
        { ClientTextId::RenderUnlimited, "FPS: sin l\xC3\xAD" "mite", "FPS: sem limite" },
        { ClientTextId::RejectMove, "El server rechaz\xC3\xB3 el movimiento", "O servidor rejeitou o movimento" },
        { ClientTextId::RejectAttackSpeed, "Ataque demasiado r\xC3\xA1pido", "Ataque r\xC3\xA1pido demais" },
        { ClientTextId::RejectSkillState, "No se pueden usar skills ahora", "N\xC3\xA3o \xC3\xA9 poss\xC3\xADvel usar skills agora" },
        { ClientTextId::RejectSkillSafeZone, "No se pueden usar skills en zona segura", "N\xC3\xA3o \xC3\xA9 poss\xC3\xADvel usar skills na zona segura" },
        { ClientTextId::RejectSkillNotLearned, "No ten\xC3\xA9s ese skill", "Voc\xC3\xAA n\xC3\xA3o tem essa skill" },
        { ClientTextId::RejectSkillDelay, "El skill todav\xC3\xAD" "a no est\xC3\xA1 listo", "A skill ainda n\xC3\xA3o est\xC3\xA1 pronta" },
        { ClientTextId::RejectSkillClass, "Tu clase no puede usar ese skill", "Sua classe n\xC3\xA3o pode usar essa skill" },
        { ClientTextId::RejectSkillSequence, "El server rechaz\xC3\xB3 el skill", "O servidor rejeitou a skill" },
        { ClientTextId::RejectSkillNoArrows, "Triple Shot necesita arco y flechas", "Triple Shot precisa de arco e flechas" },
        { ClientTextId::RejectDropRange, "Demasiado lejos para tirar el item ah\xC3\xAD", "Longe demais para largar o item a\xC3\xAD" },
        { ClientTextId::RejectNpcMissing, "Ning\xC3\xBAn NPC te est\xC3\xA1 atendiendo", "Nenhum NPC est\xC3\xA1 te atendendo" },
        { ClientTextId::RejectNpcRange, "El NPC est\xC3\xA1 demasiado lejos", "O NPC est\xC3\xA1 longe demais" },
        { ClientTextId::RejectNpcNoRepair, "Ese NPC no repara", "Esse NPC n\xC3\xA3o conserta" },
        { ClientTextId::RejectTradeRange, "Trade cancelado: est\xC3\xA1n demasiado lejos", "Troca cancelada: longe demais" },
        { ClientTextId::RejectRepairNoShop, "Abr\xC3\xAD la tienda para reparar", "Abra a loja para consertar" },
        { ClientTextId::ServerKeyMismatch, "Este server no pudo demostrar su identidad. Se cerr\xC3\xB3 la conexi\xC3\xB3n.", "Este servidor n\xC3\xA3o conseguiu provar sua identidade. A conex\xC3\xA3o foi fechada." },
        { ClientTextId::ItemOptionHuntLife, "Incrementa la vida obtenida al matar monstruos +%d%% de la vida m\xC3\xA1" "xima", "Aumenta a vida obtida ao matar monstros +%d%% da vida m\xC3\xA1" "xima" },
        { ClientTextId::ItemOptionHuntMana, "Incrementa el mana obtenido al matar monstruos +%d%% del mana m\xC3\xA1" "ximo", "Aumenta a mana obtida ao matar monstros +%d%% da mana m\xC3\xA1" "xima" },
        { ClientTextId::ItemOptionMaxAG, "Incrementa el AG m\xC3\xA1" "ximo +%d%%", "Aumenta o AG m\xC3\xA1" "ximo +%d%%" },
        { ClientTextId::HelperDamageIncrease, "Poder de ataque y poder m\xC3\xA1" "gico incrementado en %d%%", "Poder de ataque e poder m\xC3\xA1" "gico aumentados em %d%%" },
        { ClientTextId::RenderVSyncUnavailable, "VSync no disponible", "VSync indispon\xC3\xAD" "vel" },
        { ClientTextId::LauncherRequired, "Este server se juega desde el launcher, y no se encontr\xC3\xB3 en la carpeta del juego. Bajalo del sitio del server.",
          "Este servidor \xC3\xA9 jogado pelo launcher, e ele n\xC3\xA3o foi encontrado na pasta do jogo. Baixe-o do site do servidor." },
        { ClientTextId::CatalogIncomplete, "Los datos del server no llegaron completos. Abr\xC3\xAD el juego y volv\xC3\xA9 a intentarlo.",
          "Os dados do servidor n\xC3\xA3o chegaram completos. Abra o jogo e tente novamente." },
        { ClientTextId::ControlMode, "Controles: %s", "Controles: %s" },
        { ClientTextId::ControlAuto, "Autom\xC3\xA1tico", "Autom\xC3\xA1tico" },
        { ClientTextId::ControlClassic, "Cl\xC3\xA1sico", "Cl\xC3\xA1ssico" },
        { ClientTextId::ControlGamepad, "Joystick", "Joystick" },
        { ClientTextId::ControlTouch, "T\xC3\xA1" "ctil", "Toque" },
        { ClientTextId::GuardRequired, "La protecci\xC3\xB3n MU-Guard no est\xC3\xA1 activa. Cerr\xC3\xA1 el juego y volv\xC3\xA9 a abrirlo.",
          "A prote\xC3\xA7\xC3\xA3o MU-Guard n\xC3\xA3o est\xC3\xA1 ativa. Feche o jogo e abra-o novamente." },
    };
    for (const Entry& entry : entries) {
        if (entry.id != id) continue;
        if (language == USER_LANG_SPANISH) return entry.spanish;
        if (language == USER_LANG_PORTUGUESE) return entry.portuguese;
        break;
    }
    return nullptr;
}
}

const char* CClientText::Get(ClientTextId id) const
{
    const size_t index = (size_t)id;
    if (index >= Count) return "";
    if (!s_ServerText[index].empty()) return s_ServerText[index].c_str();
    const char* local = MenuFallback(id, gUserSettings.GetLanguage());
    return local ? local : English[index];
}

bool CClientText::SetServerText(size_t id, const char* utf8)
{
    if (id >= Count || !utf8 || !*utf8) return false;
    // Un formato distinto del inglés rompería el printf del que lo usa.
    if (!TextEngine::SameFormatSpecifiers(utf8, English[id])) {
        char line[160];
        Platform::TextFormat(line, "ClientText: el texto %u del server no tiene los mismos especificadores que el ingl\xC3\xA9s, se descarta", (unsigned)id);
        DbgLogPublic(line);
        return false;
    }
    s_ServerText[id] = utf8;
    return true;
}

void CClientText::ClearServerTexts()
{
    for (std::string& text : s_ServerText) text.clear();
}

// DESVIACION (DLL Language.cpp): con [Language] LangSelection el archivo pasa a
// ser `<base>_<Eng|Spn|Por><ext>`.  Sin selección, o si ese archivo no está, se
// usa el nombre del 0.97k (`<base><ext>`).
const char* LocalizedDataPath(const char* base, const char* ext, char* out, size_t capacity)
{
    const char* suffix = CUserSettings::GetLanguageSuffix(gUserSettings.GetLanguage());
    if (suffix) {
        Platform::TextFormatSecure(out, capacity, "%s_%s%s", base, suffix, ext);
        if (Platform::GetFileSystem().Exists(out)) return out;
        char line[160];
        Platform::TextFormat(line, "Idioma: falta %s, se usa %s%s", out, base, ext);
        DbgLogPublic(line);
    }
    Platform::TextFormatSecure(out, capacity, "%s%s", base, ext);
    return out;
}
