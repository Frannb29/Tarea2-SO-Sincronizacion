#pragma once

#include <atomic>
#include <cstdint>

#include "common.h"

class ControlAtomicoRW : public ControlRW {
public:
    void entrar_lectura() override;
    void salir_lectura() override;
    void entrar_escritura() override;
    void salir_escritura() override;

private:
    // R9: La implementación no debe usar un candado interno.
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free,
                  "atomic<uint64_t> debe ser lock-free");

    /*
     * Formato de la única palabra compartida:
     *
     *   bits  0-15: lectoras activas
     *   bit      16: escritora activa
     *   bits 17-31: reservados
     *   bits 32-63: escritoras esperando
     *
     * Por R1 se tiene L + E <= 1000. Por tanto:
     *   - las lectoras activas nunca superan 1000;
     *   - las escritoras esperando nunca superan 1000;
     *   - 16 bits admiten hasta 65535 lectoras;
     *   - 32 bits admiten hasta 4294967295 escritoras esperando.
     */
    static constexpr std::uint64_t LECT_MASK = 0xFFFFull;
    static constexpr std::uint64_t ESC_ACT  = 1ull << 16;
    static constexpr std::uint64_t ESP_UNO  = 1ull << 32;

    // Única palabra que contiene todo el estado de sincronización.
    std::atomic<std::uint64_t> estado{0};
};
