#include "stdafx.h"
#include "render/ResourceTables.h"
#include "scenes/ObjectRegistry.h"
#include "platform/GuardedOperation.h"
#include "game/item/ItemDefines.h"
#include "app/config/UserSettings.h"
#include "render/Terrain_Render.h"
#include "game/core/FightRing.h"
#include "game/entity/ObjectPose.h"
#include "render/WorldEffects.h"
#include "game/core/RenderDerivedState.h"
#include "render/DrawDistance.h"
#include "render/Camera.h"
#include "render/Gfx.h"
#include "render/ModelBounds.h"
#include "render/ShadowLight.h"

// External helpers
extern unsigned short __cdecl TestFrustrum2D(float x, float y, float z);
// Entity_PrepareRender se declara en functions.h (que este archivo ya incluye);
// la declaracion local de aca tenia otra firma y creaba una sobrecarga.
extern void __cdecl CErrorReport_Write(void *buf, const char *msg);
extern void __cdecl HashTable_Insert(void *ctx, void *obj, void *key);


// ── Mejora INTENCIONAL del cliente final (cámara mejorada del DLL) — NO es 1:1 ─
// El 0.97k culea objetos del mundo con CollisionRange (obj[+0xD0] ≈ -30 cross-
// units), margen pensado para la cámara estrecha original.  La cámara final del
// proyecto (DLL) muestra más área, lo que expone "popping" de estructuras
// grandes (paredes, pilares, puente de Lorencia): su anchor sale del trapezoide
// 2D mientras la parte alta del modelo sigue visible → el objeto entero
// desaparece.  Ampliamos el margen de cull (Range más negativo = más lenient)
// a un Range efectivo ≈ -300, mismo criterio que Mu 5.2 usa para objetos grandes
// (ZzzObject.cpp: CollisionRange -300 para estructuras).  Verificado contra IDA:
// el cull -30 es 1:1 con el 0.97k; esto es una desviación deliberada alineada a
// la cámara final, NO un fix de bug del port.
static const float OBJECT_CULL_EXTRA_MARGIN = 270.0f;   // -30 - 270 = Range ≈ -300

// DESVIACION: el cuadro de tiles encierra más del doble de lo que entra en la pantalla.  De cada
// objeto se prueba además la esfera de su modelo contra el frustum de verdad, y el que de tan
// lejos no se nota, por chico o por la niebla, no se dibuja ni se mueve: así el horizonte llega
// mucho más lejos con el mismo trabajo.
namespace {
struct Look {
    bool noticed = true;    // se nota desde la cámara
    bool onScreen = true;   // entra en la pantalla, o su sombra
    bool shades = true;     // está donde hay mapa de sombras
};
Look LookAt(const OBJECT& object, bool shadows)
{
    Look look;
    const float radius = ModelBounds_Radius(object.Type) * object.Scale;
    if (!(radius > 0.0f)) return look;
    float at[3] = { object.Position[0], object.Position[1], object.Position[2] };
    const float dx = at[0] - CameraPosition[0], dy = at[1] - CameraPosition[1], dz = at[2] - CameraPosition[2];
    const float distance = sqrtf(dx * dx + dy * dy + dz * dz);
    look.noticed = distance <= radius || radius * Camera_Seen(distance) >= distance * 0.0015f;
    // La luz cae en 1:2: la sombra de lo que está a `radius` del pie llega a 1.12 veces.
    look.onScreen = (Frustum_TestSphere(at, (shadows ? radius * 1.25f : radius) + 150.0f) & 0xff) != 0;
    look.shades = DrawDistance::FromHero(at[0], at[1]) < ShadowLight::Radius * 1.5f + radius;
    return look;
}
}

static void Terrain_ProcessObjects(bool simulation)
{
    // DESVIACION (DLL Antilag, ret en 0x004FD800): sin objetos del mapa.
    if (gUserSettings.GetAntilag(ANTILAG_OBJECTS)) return;
    float z_offset = 0.0f;
    if (gMapManager.GetCurrentMap() == MAP_ICARUS) {
        z_offset = -10.0f;
    }

    const bool inWorld = SceneFlag == 5 && CameraTopViewEnabled == '\0', shadows = Gfx::ShadowMaps();
    bool casting = true;
    const auto cast = [&casting](bool on) { if (on != casting) Gfx::SetShadowCasting(casting = on); };

    const FightRing::Area ring = FightRing::Current();

    SceneObjectCell* chunk_ptr = g_ObjectBucketGrid;

    int chunk_y = 8;
    do
    {
        float chunk_yf = (float)chunk_y;
        int chunk_x = 8;
        do
        {
            unsigned short vis = TestFrustrum2D(chunk_yf, (float)chunk_x, -180.0f);
            // DESVIACION: las piezas del ring están repartidas en cuatro celdas, y con el margen
            // de la celda desaparecía asomando todavía.  A ésas se las prueba también por el
            // centro del ring, con el margen de los objetos.
            if (!(char)vis && ring.Reaches(chunk_y, chunk_x))
                vis = TestFrustrum2D(ring.CenterX(), ring.CenterY(), -30.0f - OBJECT_CULL_EXTRA_MARGIN);
            if (simulation) chunk_ptr->Visible = static_cast<std::uint8_t>(vis);

            if ((char)vis != '\0' || CameraTopViewEnabled != '\0')
            {
                char *entity = static_cast<char*>(chunk_ptr->Head);
                Platform::RunValidatedOperation([&]() {
                    int chunkIter = 0;
                    while (entity != nullptr &&
                           chunkIter++ < 4096 &&
                           SceneObjects::Contains(entity))
                    {
                        if (*entity == '\0' || !Models ||
                            *(short*)(entity + 2) < 0 || *(short*)(entity + 2) >= ResourceTables::ModelCount())
                        {
                            entity = reinterpret_cast<char*>(AsObject(entity)->SceneNext);
                            continue;
                        }

                        if (SceneFlag != 5 && *(short*)(entity + 2) == 0)
                        {
                            entity = reinterpret_cast<char*>(AsObject(entity)->SceneNext);
                            continue;
                        }

                        float ex = *(float*)(entity + 0x10) * 0.01f;
                        float ey = *(float*)(entity + 0x14) * 0.01f;
                        // Range = z_offset + CollisionRange(obj[+0xD0]) - margen ampliado
                        // (mejora intencional, ver OBJECT_CULL_EXTRA_MARGIN arriba).
                        float ez = z_offset + *(float*)(entity + 0xd0) - OBJECT_CULL_EXTRA_MARGIN;
                        vis = TestFrustrum2D(ex, ey, ez);
                        const Look look = vis && inWorld ? LookAt(*AsObject(entity), shadows) : Look{};
                        if (!look.noticed) vis = 0;
                        if (simulation) AsObject(entity)->Visible = (BYTE)vis;

                        if ((char)vis != '\0' || CameraTopViewEnabled != '\0')
                        {
                            if (simulation) {
                                if (gMapManager.GetCurrentMap() == MAP_DEVIAS && *(short*)(entity + 2) == 100)
                                {
                                    void *pvSlot = AntiTamper_HashNode();
                                    *(unsigned char*)((char*)pvSlot + 0x584) = 1;
                                    HashTable_Insert(&MAIN_HASH_CLASS, pvSlot, CharacterMachine);
                                }

                                WorldEffects_Tick((intptr_t)entity);
                            } else {
                                if (look.onScreen) {
                                    cast(look.shades);
                                    RenderDerivedState_SaveObject(entity);
                                    Entity_PrepareRender((unsigned char*)entity, 0, 0, '\0');
                                }
                                // Un brillo puede asomar aunque el modelo quede afuera.
                                WorldEffects_Draw(AsObject(entity));
                            }
                        }

                        entity = reinterpret_cast<char*>(AsObject(entity)->SceneNext);
                    }
                }); // SEH adicional en Windows; nodos y tipos validados en ambos sistemas.
            }

            ++chunk_ptr;
            chunk_x += 0x10;
        }
        while (chunk_x < 0x108);

        chunk_y += 0x10;
    }
    while (chunk_y < 0x108);
    cast(true);

    // Login/char-select fallback: only seed the frustum-visible flag and let
    // Entity_RenderAll_3D drive the actual draw path.
    if (SceneFlag != 5)
    {
        int iVar = 0;
        do {
            char *entity = (char*)(CharactersClient + iVar);
            if (*entity != '\0') {
                float ex = *(float*)(entity + 0x10) * 0.01f;
                float ey = *(float*)(entity + 0x14) * 0.01f;
                float ez = z_offset + *(float*)(entity + 0xd0);
                unsigned short vis = TestFrustrum2D(ex, ey, ez);
                FieldAs(entity, AsObject(entity)->Visible) = (char)vis;
            }
            iVar += CHARACTER_STRIDE;
        } while (iVar < 400 * CHARACTER_STRIDE);
    }
}

// DESVIACION: culling, pose, estado y emisores avanzan por paso SIM.
// El draw vuelve a probar el frustum sin publicar flags del mundo ni emitir.
void Terrain_PrepareSimulation() { Terrain_ProcessObjects(true); }
void Terrain_Render() { Terrain_ProcessObjects(false); }
