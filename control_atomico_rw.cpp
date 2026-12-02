#include <thread>

#include "control_atomico_rw.h"

void ControlAtomicoRW::entrar_lectura() {
    for (;;) {
        std::uint64_t s = estado.load();

        // El recurso ocupado tiene prioridad sobre las demás causas.
        if (s & ESC_ACT) {
            ++fallos_hebra.ocupado;
            std::this_thread::yield();
            continue;
        }

        // Una escritora esperando impide la entrada de nuevas lectoras.
        if ((s >> 32) != 0) {
            ++fallos_hebra.escritores_esperando;
            std::this_thread::yield();
            continue;
        }

        // El campo tiene 16 bits, más que el máximo posible 1000.
        if ((s & LECT_MASK) == LECT_MASK) {
            ++fallos_hebra.ocupado;
            std::this_thread::yield();
            continue;
        }

        // CAS único: decide la admisión e incrementa las lectoras activas.
        if (estado.compare_exchange_weak(s, s + 1)) {
            return;
        }

        ++fallos_hebra.cas_fallido;
    }
}

void ControlAtomicoRW::salir_lectura() {
    // La hebra tiene una lectura activa; decrementa el campo inferior.
    estado.fetch_sub(1);
}

void ControlAtomicoRW::entrar_escritura() {
    // Debe registrarse antes de esperar. Desde este momento, las nuevas
    // lectoras observan escritoras esperando y no pueden ingresar.
    estado.fetch_add(ESP_UNO);

    for (;;) {
        std::uint64_t s = estado.load();

        // Si el recurso está ocupado, se cuenta como recurso ocupado.
        if ((s & ESC_ACT) || (s & LECT_MASK)) {
            ++fallos_hebra.ocupado;
            std::this_thread::yield();
            continue;
        }

        // Este CAS realiza simultáneamente:
        // - decrementa el número de escritoras esperando;
        // - marca la escritora como activa;
        // - verifica que nadie haya cambiado el recurso desde load().
        if (estado.compare_exchange_weak(s, s - ESP_UNO + ESC_ACT)) {
            return;
        }

        ++fallos_hebra.cas_fallido;
    }
}

void ControlAtomicoRW::salir_escritura() {
    // Al salir, libera el recurso exclusivo.
    estado.fetch_sub(ESC_ACT);
}
