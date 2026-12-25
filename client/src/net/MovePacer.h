#pragma once
// MovePacer.h — los 0x10 del héroe (un camino, o su casilla antes de un golpe) salen
// separados.  Sin nada del juego: lo prueba tests/DirectWalk.py.
//
// DESVIACION: el GameServer descarta en silencio el que llega a menos de 100 ms del último
// que aceptó (CGMoveRecv, LastMoveTime).  El héroe seguía un camino que el server no vio, y
// el siguiente salía de lejos: lo devolvía atrás.  Pasa cuando el juego recupera un tirón
// (hasta cinco pasos por cuadro) o cuando se camina apenas después de un golpe.  El que se
// adelanta espera acá su turno, sin frenar al héroe ni al golpe; si en el medio hay otro,
// el nuevo reemplaza al que esperaba.
#include <cstdint>
#include <cstring>

class CMovePacer
{
public:
    static constexpr int Largest = 16;   // Combat_SendMovePathPacket

    static bool IsMove(const char* packet, int size)
    {
        return size > 5 && size <= Largest && (std::uint8_t)packet[0] == 0xC1 && packet[2] == 0x10;
    }

    // Uno nuevo saldría ahora.
    bool Ready(std::uint32_t now, std::uint32_t gap) const { return m_Size == 0 && Waited(now, gap); }

    // Uno nuevo: true si sale ya, false si queda esperando.
    bool Pass(const char* packet, int size, std::uint32_t now, std::uint32_t gap)
    {
        const bool leaves = Waited(now, gap);
        m_Size = leaves ? 0 : size;
        if (leaves) Leave(now);
        else std::memcpy(m_Waiting, packet, (std::size_t)size);
        return leaves;
    }

    // El que esperaba, si ya le toca: lo copia y devuelve su tamaño, o 0.
    int Due(char (&packet)[Largest], std::uint32_t now, std::uint32_t gap)
    {
        if (m_Size == 0 || !Waited(now, gap)) return 0;
        const int size = m_Size;
        std::memcpy(packet, m_Waiting, (std::size_t)size);
        m_Size = 0;
        Leave(now);
        return size;
    }

    // El server movió al héroe: lo que se le iba a mandar ya no vale.
    void Forget() { m_Size = 0; }

private:
    bool Waited(std::uint32_t now, std::uint32_t gap) const { return !m_Sent || now - m_Last >= gap; }
    void Leave(std::uint32_t now) { m_Sent = true; m_Last = now; }

    char m_Waiting[Largest] = {};
    int m_Size = 0;
    bool m_Sent = false;
    std::uint32_t m_Last = 0;
};
