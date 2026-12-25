#pragma once

// DESVIACION: skill encendido con un click.  En el original el skill se repite
// sólo mientras se mantiene el botón derecho, y en un trackpad (click con dos
// dedos) eso no se puede sostener.  Un click corto en el mundo lo deja puesto y
// el siguiente lo apaga; mantener el botón sigue como siempre.  Con los de un
// solo objetivo, el click sobre otro monstruo cambia de objetivo sin apagarlo.
//
// Quedan afuera los que se usan de a uno: teleport, escudos, curas, mejoras e
// invocaciones.  Morir, cambiar de mapa o entrar a una zona segura lo apaga.
namespace SkillToggle
{
    // Input_OnEvent.  OnRightDown devuelve false si el click no sigue al juego:
    // el segundo de un doble click.
    bool OnRightDown();
    void OnRightUp();

    // Encendido, y con un skill elegido que se repite.
    bool IsActive();
    void TurnOff();

    // El skill elegido se repite contra un monstruo; los que se usan de a uno, no.
    bool CanRepeat();

    // Encendido con uno de área: sale siempre, hacia el lado del cursor, y el
    // héroe no persigue a nadie (Attack_CheckTarget97k).  Los demás conservan el
    // objetivo hasta que muere (ataque automático del original).
    bool FollowsCursor();

    // Caminar tiene prioridad: el skill espera a que el héroe llegue, o a que se
    // suelten las teclas.  También espera durante un trade o con el baúl abierto.
    bool IsWaiting();

    // Un click al piso durante la animación del skill se perdía (IDA lo
    // descarta); con el skill encendido queda pendiente hasta que termina.
    void HoldClick();
    bool RetryClick();
    void ClickDone();
}
