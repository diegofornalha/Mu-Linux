#pragma once
#include "net/Protocol/GameServerProtocol.h"

class CHealthBar
{
public:
    void Clear();
    void Remove(WORD index);
    // F3:E2: filas que cambiaron (se mezclan con las que ya hay).
    bool Receive(const BYTE* packet, int size);
    // % de un monstruo (0x13 al aparecer, 0x15 al recibir daño).
    void Set(WORD index, BYTE type, BYTE rateHP);
    const Proto::PMSG_HEALTH_BAR* Find(WORD index, BYTE type) const;
    void DrawViewport() const;
    bool DrawSelected(const BYTE* entity) const;

    // Lo que se dibuja: el % del server con sus animaciones ya resueltas.
    struct Look {
        float life = 0.0f, trail = 0.0f;   // vida, y hasta dónde llega el tramo recién perdido (%)
        float flash = 0.0f, pulse = 1.0f;  // destello del golpe (0 a 1), y latido de la vida baja
        BYTE rate = 0;
        bool golden = false;
    };

private:
    // DESVIACION: la barra va detrás del % del server. `life` y `trail` son los
    // valores desde los que se mueve. Relojes: el último golpe, cuándo empieza a
    // irse el tramo blanco, el último destello y cuándo volvió a tener toda la vida.
    struct Motion {
        float life = 0.0f, trail = 0.0f;
        DWORD hitAt = 0, trailAt = 0, flashAt = 0, fullAt = 0;
    };

    const Proto::PMSG_HEALTH_BAR* FindEntity(const BYTE* entity) const;
    void DrawBars() const;
    void DrawPanel(const BYTE* entity) const;
    Look LookOf(const Proto::PMSG_HEALTH_BAR* bar, bool golden, DWORD now) const;
    Proto::PMSG_HEALTH_BAR m_Entries[400]{};
    Motion m_Motion[400]{};
    int m_Count = 0;
};

extern CHealthBar gHealthBar;
