#include "stdafx.h"
#include "game/core/FightRing.h"
#include "game/core/MapManager.h"
#include "game/entity/EntityName.h"
#include "game/party/Party.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"

#include <string.h>

namespace
{
bool InParty(const CHARACTER* character)
{
    const char* name = EntityName::Get(character);
    for (int i = 0; i < PartyNumber; ++i)
        if (strcmp(Party_GetName(i), name) == 0) return true;
    return false;
}
}

FightRing::Area FightRing::Current()
{
    const int* ring = gMapManager.Current().fightRing;
    Area area;
    area.x0 = ring[0]; area.y0 = ring[1]; area.x1 = ring[2]; area.y1 = ring[3];
    return area;
}

bool FightRing::CanHit(int index)
{
    // En una guerra de guilds sólo se pelea contra el otro bando, también acá.
    const Area ring = Current();
    if (!ring.Exists() || EnableGuildWar || !Hero || index < 0 || index >= 400) return false;
    const CHARACTER* hero = AsCharacter(Hero);
    const CHARACTER* rival = AsCharacter(CharactersClient + index * CHARACTER_STRIDE);
    return rival != hero && rival->Object.Live && rival->Object.Kind == 1 && !rival->Dead
        && ring.Contains(hero->PositionX, hero->PositionY)
        && ring.Contains(rival->PositionX, rival->PositionY)
        && !InParty(rival);
}

bool FightRing::PieceLight(int type, float* rgb)
{
    if (type < FirstPiece || type > LastPiece) return false;
    const Area ring = Current();
    if (!ring.Exists()) return false;
    memcpy(rgb, BackTerrainLight + ((int)ring.CenterY() * 256 + (int)ring.CenterX()) * 3, 3 * sizeof(float));
    return true;
}

void FightRing::FlattenLight()
{
    const Area ring = Current();
    if (!ring.Exists()) return;
    for (int y = ring.y0 - 1; y <= ring.y1 + 2; ++y)
        for (int x = ring.x0 - 1; x <= ring.x1 + 2; ++x) {
            const int i = (((y & 255) << 8) + (x & 255)) * 3;
            memcpy(BackTerrainLight + i, TerrainLight + i, 3 * sizeof(float));
        }
}
