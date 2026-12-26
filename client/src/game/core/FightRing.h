#pragma once
// FightRing.h — el ring de pelea entre jugadores: un piso alto en el medio de Lorencia.
//
// DESVIACION: el 0.97k no lo tiene.  Arriba se le pega a otro jugador sin apretar Ctrl y
// matarlo no vuelve PK; en las escaleras y en la plaza sigue la zona segura.  La zona es
// fight_ring de Content/map/maps.toml, y sus piezas son objetos del mapa (RinguePiso y las
// que siguen).  El que decide es el server, con las mismas casillas: sin zona segura en
// Terrain1.att y en pk_free de Zones.toml.

namespace FightRing
{
// Casillas; las cuatro cuentan.  Sin ring no hay ninguna.
struct Area
{
    int x0 = 0, y0 = 0, x1 = -1, y1 = -1;

    bool Exists() const { return x0 <= x1 && y0 <= y1; }
    bool Contains(int x, int y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
    // Las esquinas de las casillas de arriba: ahí el terreno sube hasta el piso.
    bool Holds(int x, int y) const { return Exists() && x >= x0 && x <= x1 + 1 && y >= y0 && y <= y1 + 1; }
    // La celda de 16 x 16 casillas con ese centro tiene alguna pieza, contando el borde.
    bool Reaches(int x, int y) const
    {
        return Exists() && x0 - 1 < x + 8 && x1 + 2 > x - 8 && y0 - 1 < y + 8 && y1 + 2 > y - 8;
    }
    float CenterX() const { return (float)(x0 + x1 + 1) * 0.5f; }
    float CenterY() const { return (float)(y0 + y1 + 1) * 0.5f; }
};

// El del mapa en que se está.
Area Current();

// El personaje de ese lugar de CharactersClient es un rival: los dos están arriba, vive y no
// es de la party.  En una guerra de guilds no hay ninguno: valen las reglas de la guerra.
bool CanHit(int index);

// El ring no es un atajo: quien va de un lado a otro de la plaza lo rodea.  Sólo pasa por él
// quien está arriba o va hacia ahí.
class Detour
{
public:
    Detour(int fromX, int fromY, int toX, int toY) : m_Ring(Current())
    {
        if (m_Ring.Contains(fromX, fromY) || m_Ring.Contains(toX, toY)) m_Ring = Area();
    }
    bool Closed(int x, int y) const { return m_Ring.Contains(x, y); }

private:
    Area m_Ring;
};

// Las piezas en [map.0.objects].  Toman todas la luz del centro: con la del terreno, que
// cambia de una casilla a otra y con cada fuego, se notarían las juntas.  false si `type` no
// es una pieza.
constexpr int FirstPiece = 134, LastPiece = 139;
bool PieceLight(int type, float* rgb);

// Al cargar el mapa: el piso y los costados tapan la rampa que hace el terreno en el borde,
// y esa inclinación no tiene que oscurecer a quien está ahí.
void FlattenLight();

// El piso está 1 por encima del terreno: lo que se pinta en el suelo va un poco más arriba.
constexpr float DecalLift = 2.0f;
}
