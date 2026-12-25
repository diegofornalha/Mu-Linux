// Entity_RenderAll_3D.cpp
// Entity_RenderAll_3D @ 0x0045AB00  (51 lines, decompile completo)
//
// Itera el array global de entidades y para cada una activa y visible llama
// a Entity_UpdateRender. También aplica overrides de física al player local
// cuando está en juego (SceneFlag == 5) y tiene flag de colisión activo.
//
// ── ARRAY DE ENTIDADES ────────────────────────────────────────────────────────
//
//   Base:   DAT_07abf5d0
//   Stride: 0x394 bytes por entidad
//   Límite: iVar3 < 0x59740  → ~409 entidades máximo
//   Local player: DAT_07abf5d8 (apunta a la primera entrada del array + stride del slot)
//
// ── DECOMPILE COMPLETO ────────────────────────────────────────────────────────
//
//   void Entity_RenderAll_3D(void)
//   {
//     int iVar3 = 0;
//     DAT_07abf5d4 = 0;          // reset contador de entidades visibles
//     DAT_07abf5e8 = 0;          // reset flag extra
//     int iVar2 = 0;             // índice entidad
//     do {
//       char *pcVar1 = (char*)(DAT_07abf5d0 + iVar3);   // puntero entidad
//
//       if (pcVar1 == DAT_07abf5d8                       // es el player local
//        && (DAT_07abf5d8[0x1c0] & 4) != 0              // flag de colisión/física activo
//        && SceneFlag == 5) {                         // SceneFlag == InGame
//
//         // Override de física: fuerza velocidades a valores fijos
//         // Probablemente resetea velocidad al colisionar con terreno
//         pcVar1[0x130] = '\0'; pcVar1[0x131] = '\0';
//         pcVar1[0x132] = 'z';  pcVar1[0x133] = 'D';   // float: ~0x447a0000 ≈ 1000.0f (vel X)
//         pcVar1[0x15c] = '\0'; pcVar1[0x15d] = '\0';
//         pcVar1[0x15e] = -0x80; pcVar1[0x15f] = '?';  // float: ~0x3f800000 = 1.0f (vel Y?)
//         pcVar1[0x14c] = '\0'; pcVar1[0x14d] = '\0';
//         pcVar1[0x14e] = -0x80; pcVar1[0x14f] = '?';  // float: ~0x3f800000 = 1.0f
//         pcVar1[0x13c] = '\0'; pcVar1[0x13d] = '\0';
//         pcVar1[0x13e] = -0x80; pcVar1[0x13f] = '?';  // float: ~0x3f800000 = 1.0f
//       }
//       else if (pcVar1[0] != '\0'                      // entidad activa
//             && pcVar1[0x160] != '\0') {               // entidad visible (frustum)
//
//         DAT_07abf5d4 += 1;                            // contador visibles
//         // Determina si es el jugador local (slot especial)
//         uint is_local = (iVar2 == SelectedCharacter || iVar2 == SelectedNpc) ? 1 : 0;
//         RenderCharacter(entity, entity, is_local);        // Entity_UpdateRender
//       }
//
//       iVar3 += 0x394;   // siguiente entidad
//       iVar2 += 1;
//     } while (iVar3 < 0x59740);
//   }
//
// ── CAMPOS DE ENTIDAD ─────────────────────────────────────────────────────────
//
//   entity[+0x00]   — byte: active flag
//   entity[+0x160]  — byte: frustum visibility (escrito por Terrain_Render)
//   entity[+0x1c0]  — uint: flags; bit 2 (0x4) = colisión/física activa
//   entity[+0x130]  — float: override velocidad A (=1000.0f cuando bit2 activo)
//   entity[+0x13c]  — float: override velocidad B (=1.0f)
//   entity[+0x14c]  — float: override velocidad C (=1.0f)
//   entity[+0x15c]  — float: override velocidad D (=1.0f)
//
// ── GLOBALS ───────────────────────────────────────────────────────────────────
//
//   DAT_07abf5d0  — base del array de entidades
//   DAT_07abf5d4  — contador de entidades visibles este frame (reset aquí)
//   DAT_07abf5d8  — puntero a la entidad del jugador local (dentro del array)
//   DAT_07abf5e8  — flag extra (reset a 0)
//   SceneFlag  — SceneFlag (5 = InGame)
//   SelectedCharacter  — slot index A del jugador local (para identificación)
//   SelectedNpc  — slot index B del jugador local
//
// ── FUNCIÓN CROSS-REFERENCE ───────────────────────────────────────────────────
//
//   RenderCharacter  → Entity_UpdateRender(entity, entity, is_local_player)
//                   Actualiza el estado de renderizado de la entidad (animación, posición, etc.)

#include "stdafx.h"
#include "render/Gfx.h"
#include "render/EffectIds.h"
#include "render/EffectPools.h"
#include "render/Entity_RenderAll_3D.h"
#include "game/entity/ObjectPose.h"
#include "render/WaterProfiles.h"
#include "render/FirstPerson.h"
#include <cstring>
#include <cmath>

// DESVIACION (agua mejorada): lo que nada en un cauce hondo (Tamachan en el
// foso de Lorencia) está a la altura del agua vieja, muy por debajo de la
// superficie nueva. Se dibuja antes del agua, con el lomo a flor de agua, así
// el agua lo cubre como a algo que nada. Entity_RenderAll_3D lo saltea.
static unsigned char swimmerDrawn[400];

// Tamachan (efecto MODEL_TAMA) flota entre 5 y 40 sobre el agua del mapa
// (Tamachan_Move); con el agua nueva, el agua del mapa queda en el fondo del
// cauce. Se dibuja corrido a la superficie nueva, hundido lo justo para que
// flotando asome el lomo y al saltar salga entero, y antes del agua para que
// ésta lo cubra. Devuelve cuánto hay que subirlo, o 0 si no está en un cauce.
float Water_TamachanLift(const char* effect)
{
    if (!Gfx::WaterEnabled()) return 0.0f;
    const OBJECT* o = (const OBJECT*)effect;
    const float surface = WaterProfiles::DeepSurfaceAt(o->Position[0], o->Position[1]);
    if (surface < -1.0e8f) return 0.0f;
    // +60: el punto de aparición, a la altura del agua del mapa. -8: el plano va
    // 8 por encima del agua; -2: apenas hundido, flota.
    const float base = *(const float*)(effect + 60);
    const float lift = (surface - 8.0f) - base - 2.0f;
    return lift > 0.0f ? lift : 0.0f;
}

void Entity_RenderTamachan(void)
{
    if (!Gfx::WaterEnabled()) return;
    for (int i = 0; i < kEffectPoolSize; ++i) {
        char* o = (char*)&Effects[i];
        if (!*o || AsObject(o)->Type != MODEL_TAMA) continue;
        const float lift = Water_TamachanLift(o);
        if (lift <= 0.0f) continue;
        float* position = AsObject(o)->Position;
        if (!Frustum_TestSphere(position, 400.0f)) continue;
        const float saved = position[2];
        position[2] += lift;
        Entity_PrepareRender((unsigned char*)o, 0, 0, 0);
        // Desplaza agua según cuánto está hundido: flotando (5 sobre el agua
        // del mapa) entero, saltando (40) nada. Las ondas salen del cambio.
        const float surface = WaterProfiles::DeepSurfaceAt(position[0], position[1]);
        float sunk = (surface + 30.0f - position[2]) / 35.0f;
        sunk = sunk < 0.0f ? 0.0f : (sunk > 1.0f ? 1.0f : sunk);
        const float body[3] = {10.0f * sunk, 60.0f, 0.0f};
        Gfx::WorldWaterLight(position, body, true);
        position[2] = saved;
    }
}

void Entity_RenderSwimmers(void)
{
    std::memset(swimmerDrawn, 0, sizeof(swimmerDrawn));
    if (SceneFlag != 5) return;
    ObjectPose_BeginBatch();
    for (int slot = 0; slot < 400; ++slot) {
        char* entity = (char*)(CharactersClient + slot * CHARACTER_STRIDE);
        if (entity == Hero || *entity == '\0' || FieldAs(entity, AsObject(entity)->Visible) == '\0') continue;
        float* position = AsObject(entity)->Position;
        const float surface = WaterProfiles::DeepSurfaceAt(position[0], position[1]);
        if (surface < position[2] + 30.0f) continue;
        const float saved = position[2];
        // Hundido hasta que sólo asome el lomo (un 25 % de su alto).
        float height = AsObject(entity)->BoundingBoxMax[2];
        if (height < 20.0f || height > 400.0f) height = 80.0f;
        position[2] = surface - height * 0.75f;
        void* hover = ((slot == SelectedCharacter) || (slot == SelectedNpc)) ? (void*)0x1 : nullptr;
        RenderCharacter((undefined4*)entity, (undefined4*)entity, (undefined4*)hover);
        position[2] = saved;
        swimmerDrawn[slot] = 1;
    }
    ObjectPose_EndBatch();
}


// IDA: Entity_RenderAll_3D (0x0045AB00)
// Iterates entity array, resets the local player's velocity fields if in InGame,
// then calls Entity_UpdateRender for each active entity.
// Defined as Entity_RenderAll_3D to match callers (Scene_Login, Scene_CharSelect, etc.).
void Entity_RenderAll_3D(void)
{
    char       *pcVar1;
    int         iVar2;   // entity slot index
    int         iVar3;   // byte offset
    undefined4 *puVar4;


    ObjectPose_BeginBatch();
    iVar3 = 0;
    DAT_07abf5d4 = 0;
    _DAT_07abf5e8 = 0;
    iVar2 = 0;

    do {
        pcVar1 = (char *)(CharactersClient + iVar3);


        // DESVIACION: las branches del IDA original tienen condiciones que en nuestro
        // build nunca matchean (flag bit 2, visibility flag), así que el héroe se
        // detecta ANTES que cualquier otra cosa y se fuerza su render.
        if (pcVar1 == Hero && SceneFlag == 5 && *pcVar1 != '\0') {
            // Reset velocity / motion fields (per IDA original).
            // Los bytes del binario son 00 00 7A 44 (1000.0f) y tres veces
            // 00 00 80 3F (1.0f).
            AsObject(pcVar1)->OBB[0]  = 1000.0f;
            AsObject(pcVar1)->OBB[11] = 1.0f;
            AsObject(pcVar1)->OBB[7]  = 1.0f;
            AsObject(pcVar1)->OBB[3]  = 1.0f;

            FieldAs(pcVar1, AsObject(pcVar1)->Visible) = 1;   // force visible flag
            // El 3er param de RenderCharacter es el flag de HOVER/highlight (dibuja el
            // borde de selección). El IDA pasa `(slot == SelectedCharacter || SelectedNpc)`
            // y el Hero está EXCLUIDO de esos: va 0.
            // DESVIACION: desde los ojos su propio cuerpo taparía todo.
            if (!FirstPerson::Inside())
                RenderCharacter((undefined4 *)pcVar1, (undefined4 *)pcVar1, (undefined4 *)0);
        } else if (swimmerDrawn[iVar2]) {
            DAT_07abf5d4 = DAT_07abf5d4 + 1;
        } else if ((*pcVar1 != '\0') && (FieldAs(pcVar1, AsObject(pcVar1)->Visible) != '\0')) {
            DAT_07abf5d4 = DAT_07abf5d4 + 1;
            // is_local_player = (slot == SelectedCharacter || slot == SelectedNpc)
            puVar4 = ((iVar2 == SelectedCharacter) || (iVar2 == SelectedNpc))
                     ? (undefined4 *)0x1 : (undefined4 *)0x0;
            RenderCharacter((undefined4 *)pcVar1, (undefined4 *)pcVar1, puVar4);
        }

        iVar3 += CHARACTER_STRIDE;
        iVar2++;
    } while (iVar3 < 400 * CHARACTER_STRIDE);   // 0x59740 = 400 entities × 0x394
    ObjectPose_EndBatch();
    std::memset(swimmerDrawn, 0, sizeof(swimmerDrawn));
}
