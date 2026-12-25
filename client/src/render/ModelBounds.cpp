// ModelBounds.cpp — ver ModelBounds.h.
#include "stdafx.h"
#include "render/ModelBounds.h"
#include "render/ResourceTables.h"
#include "assets/model/ModelTypes.h"
#include "game/core/MapManager.h"
#include "functions.h"
#include "globals.h"
#include <cmath>
#include <vector>

// La cuenta de BMD_Animation con el modelo derecho y en el origen; en vez de cada vértice, las
// esquinas de la caja de cada hueso (BMD_CreateBoundingBox).
static float Measure(const BMD& model)
{
    const int boneCount = model.NumBones, actionCount = model.NumActions;
    if (boneCount <= 0 || boneCount > 200 || actionCount <= 0 || !model.Bones || !model.Actions) return 0.0f;
    const auto* bones = reinterpret_cast<const ModelAnimationBone*>(model.Bones);
    const auto* actions = reinterpret_cast<const ModelAnimationAction*>(model.Actions);
    static float pose[200][12];
    float farthest = 0.0f;
    for (int action = 0; action < actionCount; ++action)
        for (int frame = 0; frame < actions[action].FrameCount; ++frame)
            for (int i = 0; i < boneCount; ++i) {
                const ModelAnimationBone& bone = bones[i];
                if (bone.Dummy) continue;
                const int parent = bone.Parent;
                if (parent >= i || (parent >= 0 && bones[parent].Dummy)) return 0.0f;
                const ModelAnimationKeys& keys = bone.Keys[action];
                float local[12] = {};
                QuatToMatrix(keys.Quaternions + frame * 4, local, 0, 0);
                // La raíz de una acción que camina en el lugar no avanza.
                const float* place = keys.Positions + (i == 0 && actions[action].LockPositions ? 0 : frame * 3);
                local[3] = place[0]; local[7] = place[1]; local[11] = keys.Positions[frame * 3 + 2];
                if (parent < 0) memcpy(pose[i], local, sizeof(local));
                else R_ConcatTransforms(pose[parent], local, pose[i]);
                if (!bone.BoundingBoxEnabled) continue;
                float corners[8][3];
                memcpy(corners, bone.BoundingBox, sizeof(corners));
                for (float* corner : corners) {
                    float at[3];
                    Vector_Transform(corner, pose[i], at);
                    farthest = fmaxf(farthest, at[0] * at[0] + at[1] * at[1] + at[2] * at[2]);
                }
            }
    // Entre dos cuadros puede pasarse un poco.
    return std::isfinite(farthest) ? sqrtf(farthest) * 1.05f : 0.0f;
}

float ModelBounds_Radius(int type)
{
    // Cada mapa carga los suyos en los mismos lugares.
    struct Known { const void* meshes; const void* bones; float radius; };
    static std::vector<Known> known;
    static int map = -1;
    if (map != (int)gMapManager.GetCurrentMap()) { map = (int)gMapManager.GetCurrentMap(); known.clear(); }
    if (type < 0 || (std::size_t)type >= ResourceTables::ModelCount()) return 0.0f;
    if ((std::size_t)type >= known.size()) known.resize(type + 1, Known{ nullptr, nullptr, 0.0f });
    const BMD& model = AsModel(Models)[type];
    Known& entry = known[type];
    if (entry.meshes != model.Meshs || entry.bones != model.Bones) entry = { model.Meshs, model.Bones, Measure(model) };
    return entry.radius;
}
