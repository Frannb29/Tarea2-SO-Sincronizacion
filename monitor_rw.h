#pragma once
#include <condition_variable>
#include <deque>
#include <mutex>
#include <unordered_map>
#include "common.h"

class MonitorRW : public ControlRW {
public:
    explicit MonitorRW(Politica p);
    void entrar_lectura() override;
    void salir_lectura() override;
    void entrar_escritura() override;
    void salir_escritura() override;
    std::vector<AnotacionTraza> obtener_traza();
    void activar_traza(bool b);

private:
    struct SolicitudFifo {
        Tipo tipo;
        long turno;
    };

    Politica politica;

    // Candado del monitor: garantiza exclusión mutua en todos los métodos públicos
    std::mutex m;

    // Registro de eventos (Pide, Entra, Sale) protegido por el mismo mutex 'm'
    std::vector<AnotacionTraza> traza;
    bool traza_activa = true;
    void anotar(Tipo t, Accion a, long turno = -1);

    // Colas de espera pasiva (sin consumo de CPU) separadas por tipo de hebra
    std::condition_variable cv_lectores;
    std::condition_variable cv_escritores;
    std::condition_variable cv_fifo;

    // Variables de estado interno del monitor (solo modificables bajo mutex 'm')
    int lect_act = 0;     // Lectoras leyendo actualmente dentro del recurso
    int lect_esp = 0;     // Lectoras bloqueadas esperando entrar
    bool esc_act = false; // True si hay una escritora modificando el recurso
    int esc_esp = 0;      // Escritoras bloqueadas esperando entrar
    long turno_fifo = 0;
    std::deque<SolicitudFifo> cola_fifo;
    std::unordered_map<int, long> turnos_activos;

    // Política A: Prioridad de lectores
    void entrar_lectura_lectores();
    void salir_lectura_lectores();
    void entrar_escritura_lectores();
    void salir_escritura_lectores();

    // Política B: Prioridad de escritores
    void entrar_lectura_escritores();
    void salir_lectura_escritores();
    void entrar_escritura_escritores();
    void salir_escritura_escritores();

    // Política C: FIFO
    void entrar_lectura_fifo();
    void salir_lectura_fifo();
    void entrar_escritura_fifo();
    void salir_escritura_fifo();
};
