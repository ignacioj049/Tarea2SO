// monitor_rw.h -- Parte I: monitor de lectores y escritores con tres políticas.
#pragma once

#include <condition_variable>
#include <mutex>
#include <vector>

#include "rw_common.h"

class MonitorRW : public ControlRW {
public:
    // con_traza = false desactiva la traza de R6 (parámetro "notraza", solo para E2).
    explicit MonitorRW(Politica p, bool con_traza = true);

    void entrar_lectura() override;
    void salir_lectura() override;
    void entrar_escritura() override;
    void salir_escritura() override;

    // Copia de la traza, tomada en exclusión mutua (R6).
    std::vector<AnotacionTraza> obtener_traza();

private:
    // Solo se llama con el mutex del monitor tomado.
    void anotar(Tipo t, Accion a, long turno);

    const Politica politica;
    const bool con_traza;

    std::mutex m;                          // mutex del monitor
    std::vector<AnotacionTraza> traza;     // traza de admisión (R6)

    // Variables de condición (una por clase de espera):
    std::condition_variable cv_lect;       // lectoras esperando (políticas Lectores y Escritores)
    std::condition_variable cv_esc;        // escritoras esperando (políticas Lectores y Escritores)
    std::condition_variable cv_fifo;       // todas las solicitudes esperando su turno (FIFO)

    // Estado de admisión (privado, protegido por m):
    int  lect_activas   = 0;      // lectoras que entraron y no han salido
    bool esc_activa     = false;  // hay una escritora dentro
    int  lect_esperando = 0;      // lectoras que pidieron y no han entrado
    int  esc_esperando  = 0;      // escritoras que pidieron y no han entrado

    // Solo FIFO:
    long prox_turno     = 0;      // próximo turno a repartir (se asigna al registrarse)
    long turno_a_admitir = 0;     // turno de la próxima solicitud que puede ser admitida
};
