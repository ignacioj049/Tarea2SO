// control_atomico_rw.h -- Parte II: prioridad de escritores con std::atomic y CAS.
#pragma once

#include <atomic>
#include <cstdint>

#include "rw_common.h"

class ControlAtomicoRW : public ControlRW {
public:
    ControlAtomicoRW() = default;

    void entrar_lectura() override;
    void salir_lectura() override;
    void entrar_escritura() override;
    void salir_escritura() override;

private:
    // Garantiza que la palabra atómica no usa un candado interno del compilador/SO (R9).
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

    // Formato de la palabra de 64 bits:
    //   [bits  0..15] lect_activas  (16 bits, max 65535; con L+E <= 1000 nunca desborda)
    //   [bit      16] esc_activa    (1 bit: 0 o 1)
    //   [bits 17..32] esc_esperando (16 bits, max 65535; con L+E <= 1000 nunca desborda)
    //   [bits 33..63] reservado     (0)
    static constexpr int SHIFT_LECT_ACT   = 0;
    static constexpr int SHIFT_ESC_ACT    = 16;
    static constexpr int SHIFT_ESC_ESP    = 17;

    static constexpr std::uint64_t MASK_LECT_ACT = 0xFFFFULL << SHIFT_LECT_ACT;
    static constexpr std::uint64_t BIT_ESC_ACT   = 1ULL << SHIFT_ESC_ACT;
    static constexpr std::uint64_t MASK_ESC_ESP  = 0xFFFFULL << SHIFT_ESC_ESP;

    static constexpr std::uint64_t UNO_LECT_ACT  = 1ULL << SHIFT_LECT_ACT;
    static constexpr std::uint64_t UNO_ESC_ESP   = 1ULL << SHIFT_ESC_ESP;

    std::atomic<std::uint64_t> estado{0};
};