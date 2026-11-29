// control_atomico_rw.cpp -- Parte II: prioridad de escritores con std::atomic y CAS.
#include "control_atomico_rw.h"

#include <thread>

void ControlAtomicoRW::entrar_lectura() {
    std::uint64_t esperado = estado.load();
    while (true) {
        const bool esc_activa = (esperado & BIT_ESC_ACT) != 0;
        const std::uint64_t esc_esp = (esperado & MASK_ESC_ESP) >> SHIFT_ESC_ESP;

        // R10: si se cumple más de una causa (escritora activa y escritoras esperando),
        // se cuenta como recurso ocupado.
        if (esc_activa) {
            fallos_hebra.ocupado++;
            std::this_thread::yield();
            esperado = estado.load();
            continue;
        }
        if (esc_esp > 0) {
            fallos_hebra.esc_esperando++;
            std::this_thread::yield();
            esperado = estado.load();
            continue;
        }

        // Punto de decisión atómico: solo si esc_activa == 0 y esc_esperando == 0,
        // incrementamos lect_activas en 1 mediante CAS sobre la misma palabra.
        const std::uint64_t nuevo = esperado + UNO_LECT_ACT;
        if (estado.compare_exchange_weak(esperado, nuevo)) {
            return;
        }

        // CAS fallido (otra hebra modificó la palabra o fallo espurio).
        // compare_exchange_weak ya actualizó `esperado` con el valor vigente.
        fallos_hebra.cas++;
    }
}

void ControlAtomicoRW::salir_lectura() {
    // Decrementa en 1 el campo lect_activas sin alterar esc_activa ni esc_esperando.
    estado.fetch_sub(UNO_LECT_ACT);
}

void ControlAtomicoRW::entrar_escritura() {
    // R9: la escritora debe quedar registrada como esperando antes de reintentar
    // su admisión, bloqueando desde este instante el ingreso de nuevas lectoras.
    std::uint64_t esperado = estado.fetch_add(UNO_ESC_ESP) + UNO_ESC_ESP;

    while (true) {
        const std::uint64_t lect_act = (esperado & MASK_LECT_ACT) >> SHIFT_LECT_ACT;
        const bool esc_activa = (esperado & BIT_ESC_ACT) != 0;

        if (lect_act > 0 || esc_activa) {
            fallos_hebra.ocupado++;
            std::this_thread::yield();
            esperado = estado.load();
            continue;
        }

        // Recurso libre: en el mismo CAS descuenta 1 de esc_esperando y marca esc_activa = 1.
        const std::uint64_t nuevo = (esperado - UNO_ESC_ESP) | BIT_ESC_ACT;
        if (estado.compare_exchange_weak(esperado, nuevo)) {
            return;
        }

        fallos_hebra.cas++;
    }
}

void ControlAtomicoRW::salir_escritura() {
    // Libera el bit esc_activa restándolo atómicamente (estaba garantizado en 1).
    estado.fetch_sub(BIT_ESC_ACT);
}