// monitor_rw.cpp -- Parte I: monitor de lectores y escritores.
//
// Todos los métodos públicos toman el mutex `m` al comenzar (unique_lock) y lo
// liberan al retornar. Las esperas usan wait(lock, predicado), que equivale a un
// ciclo while alrededor de wait(lock): libera el mutex mientras espera y lo
// recupera antes de reevaluar el predicado.
//
// Condiciones de admisión (todas se evalúan con el mutex tomado):
//
//   Lectores  : lectora  -> !esc_activa
//               escritora-> lect_activas==0 && !esc_activa && lect_esperando==0
//   Escritores: lectora  -> !esc_activa && esc_esperando==0
//               escritora-> lect_activas==0 && !esc_activa
//   FIFO      : cualquiera -> mi turno == turno_a_admitir
//               lectora  -> además !esc_activa
//               escritora-> además lect_activas==0 && !esc_activa
//               Al entrar, turno_a_admitir++ (así lectoras consecutivas entran
//               juntas, y una escritora detiene a todas las solicitudes posteriores).

#include "monitor_rw.h"

MonitorRW::MonitorRW(Politica p, bool con_traza_) : politica(p), con_traza(con_traza_) {}

void MonitorRW::anotar(Tipo t, Accion a, long turno) {
    if (!con_traza) return;
    traza.push_back(AnotacionTraza{id_hebra, t, a, turno});
}

std::vector<AnotacionTraza> MonitorRW::obtener_traza() {
    std::unique_lock<std::mutex> lk(m);
    return traza;
}

void MonitorRW::entrar_lectura() {
    std::unique_lock<std::mutex> lk(m);

    // El turno se asigna al registrarse en el monitor (R5): el orden de llegada
    // es el orden en que se toma el mutex, y queda fijado por prox_turno.
    long turno = (politica == Politica::Fifo) ? prox_turno++ : -1;
    anotar(Tipo::Lectora, Accion::Pide, turno);
    lect_esperando++;

    switch (politica) {
    case Politica::Lectores:
        cv_lect.wait(lk, [&] { return !esc_activa; });
        break;
    case Politica::Escritores:
        cv_lect.wait(lk, [&] { return !esc_activa && esc_esperando == 0; });
        break;
    case Politica::Fifo:
        cv_fifo.wait(lk, [&] { return turno == turno_a_admitir && !esc_activa; });
        break;
    }

    lect_esperando--;
    lect_activas++;
    if (politica == Politica::Fifo) {
        turno_a_admitir++;          // habilita al siguiente turno (¿otra lectora?)
        cv_fifo.notify_all();
    }
    anotar(Tipo::Lectora, Accion::Entra, turno);
}

void MonitorRW::salir_lectura() {
    std::unique_lock<std::mutex> lk(m);
    lect_activas--;
    anotar(Tipo::Lectora, Accion::Sale, -1);   // el turno no se necesita al salir

    if (lect_activas == 0) {                   // solo ahora puede entrar una escritora
        if (politica == Politica::Fifo) cv_fifo.notify_all();
        else                            cv_esc.notify_all();
    }
}

void MonitorRW::entrar_escritura() {
    std::unique_lock<std::mutex> lk(m);

    long turno = (politica == Politica::Fifo) ? prox_turno++ : -1;
    anotar(Tipo::Escritora, Accion::Pide, turno);
    esc_esperando++;        // desde aquí, en prioridad de escritores, no entran nuevas lectoras

    switch (politica) {
    case Politica::Lectores:
        cv_esc.wait(lk, [&] { return lect_activas == 0 && !esc_activa && lect_esperando == 0; });
        break;
    case Politica::Escritores:
        cv_esc.wait(lk, [&] { return lect_activas == 0 && !esc_activa; });
        break;
    case Politica::Fifo:
        cv_fifo.wait(lk, [&] { return turno == turno_a_admitir && lect_activas == 0 && !esc_activa; });
        break;
    }

    esc_esperando--;
    esc_activa = true;
    if (politica == Politica::Fifo) turno_a_admitir++;  // nadie puede entrar hasta que salga
    anotar(Tipo::Escritora, Accion::Entra, turno);
}

void MonitorRW::salir_escritura() {
    std::unique_lock<std::mutex> lk(m);
    esc_activa = false;
    anotar(Tipo::Escritora, Accion::Sale, -1);

    if (politica == Politica::Fifo) {
        cv_fifo.notify_all();
    } else {
        // Se despierta a ambos grupos; cada predicado decide quién puede entrar
        // según la política (lectoras pendientes en Lectores, escritoras en Escritores).
        cv_lect.notify_all();
        cv_esc.notify_all();
    }
}
