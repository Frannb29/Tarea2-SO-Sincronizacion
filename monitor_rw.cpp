// MOCK de MonitorRW
// exclusion mutua correcta, pero solo prioridad de escritores, ignora 'politica'
#include "monitor_rw.h"

MonitorRW::MonitorRW(Politica p) : politica(p) {}

// Registra un evento en la traza. Debe llamarse SIEMPRE teniendo adquirido el mutex 'm'.
void MonitorRW::anotar(Tipo t, Accion a, long turno) {
    if (traza_activa) traza.push_back({id_hebra, t, a, turno});
}


void MonitorRW::activar_traza(bool b) {
    std::lock_guard<std::mutex> g(m);
    traza_activa = b;
}

std::vector<AnotacionTraza> MonitorRW::obtener_traza() {
    std::lock_guard<std::mutex> g(m);
    return traza;
}


// - Despacho de métodos públicos según la política elegida -
void MonitorRW::entrar_lectura() {
    switch (politica) {
        case Politica::Lectores:   entrar_lectura_lectores(); break;
        case Politica::Escritores: entrar_lectura_escritores(); break;
        case Politica::Fifo:       entrar_lectura_fifo(); break;
    }
}

void MonitorRW::salir_lectura() {
    switch (politica) {
        case Politica::Lectores:   salir_lectura_lectores(); break;
        case Politica::Escritores: salir_lectura_escritores(); break;
        case Politica::Fifo:       salir_lectura_fifo(); break;
    }
}
void MonitorRW::entrar_escritura() {
    switch (politica) {
        case Politica::Lectores:   entrar_escritura_lectores(); break;
        case Politica::Escritores: entrar_escritura_escritores(); break;
        case Politica::Fifo:       entrar_escritura_fifo(); break;
    }
}
void MonitorRW::salir_escritura() {
    switch (politica) {
        case Politica::Lectores:   salir_escritura_lectores(); break;
        case Politica::Escritores: salir_escritura_escritores(); break;
        case Politica::Fifo:       salir_escritura_fifo(); break;
    }
}

// POLÍTICA A: PRIORIDAD DE LECTORES (R3)

void MonitorRW::entrar_lectura_lectores() {
    std::unique_lock<std::mutex> lk(m); // Adquiere exclusión mutua del monitor
    anotar(Tipo::Lectora, Accion::Pide);

    lect_esp++;
    // Solo espera si hay una escritora activa (ignora escritoras esperando)
    while (esc_act) {
        cv_lectores.wait(lk); // Libera 'm' y duerme hasta recibir notificación
    }
    lect_esp--;
    lect_act++;

    anotar(Tipo::Lectora, Accion::Entra);
} // 'lk' libera 'm' automáticamente al salir de la función (RAII)

void MonitorRW::salir_lectura_lectores() {
    std::unique_lock<std::mutex> lk(m);
    lect_act--;
    anotar(Tipo::Lectora, Accion::Sale);

    // Solo despierta a una escritora si ya no quedan lectoras leyendo NI esperando
    if (lect_act == 0 && lect_esp == 0 && esc_esp > 0) {
        cv_escritores.notify_one();
    }
}

void MonitorRW::entrar_escritura_lectores() {
    std::unique_lock<std::mutex> lk(m);
    anotar(Tipo::Escritora, Accion::Pide);

    esc_esp++;
    // Espera si hay alguien dentro O si hay lectoras pendientes por entrar
    while (esc_act || lect_act > 0 || lect_esp > 0) {
        cv_escritores.wait(lk);
    }
    esc_esp--;
    esc_act = true;

    anotar(Tipo::Escritora, Accion::Entra);
}

void MonitorRW::salir_escritura_lectores() {
    std::unique_lock<std::mutex> lk(m);
    esc_act = false;
    anotar(Tipo::Escritora, Accion::Sale);

    // Prioridad a lectoras: si hay lectoras esperando, entran TODAS juntas
    if (lect_esp > 0) {
        cv_lectores.notify_all();
    } else if (esc_esp > 0) {
        cv_escritores.notify_one();
    }
}

// POLÍTICA B: PRIORIDAD DE ESCRITORES (R4)

void MonitorRW::entrar_lectura_escritores() {
    std::unique_lock<std::mutex> lk(m);
    anotar(Tipo::Lectora, Accion::Pide);

    lect_esp++;
    // Se bloquea si hay una escritora activa O si hay escritoras esperando
    while (esc_act || esc_esp > 0) {
        cv_lectores.wait(lk);
    }
    lect_esp--;
    lect_act++;

    anotar(Tipo::Lectora, Accion::Entra);
}

void MonitorRW::salir_lectura_escritores() {
    std::unique_lock<std::mutex> lk(m);
    lect_act--;
    anotar(Tipo::Lectora, Accion::Sale);

    // Si fui la última lectora en salir y hay escritoras esperando, despierto a una
    if (lect_act == 0 && esc_esp > 0) {
        cv_escritores.notify_one();
    }
}

void MonitorRW::entrar_escritura_escritores() {
    std::unique_lock<std::mutex> lk(m);
    anotar(Tipo::Escritora, Accion::Pide);

    esc_esp++;
    // Solo espera mientras el recurso esté ocupado (no cede paso a lectoras esperando)
    while (esc_act || lect_act > 0) {
        cv_escritores.wait(lk);
    }
    esc_esp--;
    esc_act = true;

    anotar(Tipo::Escritora, Accion::Entra);
}


void MonitorRW::salir_escritura_escritores() {
    std::unique_lock<std::mutex> lk(m);
    esc_act = false;
    anotar(Tipo::Escritora, Accion::Sale);

    // Prioridad a escritoras: primero atiende otra escritora; solo si no hay, libera lectoras
    if (esc_esp > 0) {
        cv_escritores.notify_one();
    } else if (lect_esp > 0) {
        cv_lectores.notify_all();
    }
}

// POLÍTICA C: FIFO (R5)

void MonitorRW::entrar_lectura_fifo() {
    std::unique_lock<std::mutex> lk(m);
    long turno = turno_fifo++;
    anotar(Tipo::Lectora, Accion::Pide, turno);
    cola_fifo.push_back({Tipo::Lectora, turno});

    while (esc_act || cola_fifo.front().tipo != Tipo::Lectora ||
           cola_fifo.front().turno != turno) {
        cv_fifo.wait(lk);
    }

    cola_fifo.pop_front();
    lect_act++;
    turnos_activos.emplace(id_hebra, turno);
    anotar(Tipo::Lectora, Accion::Entra, turno);
    cv_fifo.notify_all();
}

void MonitorRW::salir_lectura_fifo() {
    std::unique_lock<std::mutex> lk(m);
    lect_act--;
    auto it = turnos_activos.find(id_hebra);
    long turno = it->second;
    turnos_activos.erase(it);
    anotar(Tipo::Lectora, Accion::Sale, turno);
    cv_fifo.notify_all();
}

void MonitorRW::entrar_escritura_fifo() {
    std::unique_lock<std::mutex> lk(m);
    long turno = turno_fifo++;
    anotar(Tipo::Escritora, Accion::Pide, turno);
    cola_fifo.push_back({Tipo::Escritora, turno});

    while (esc_act || lect_act > 0 ||
           cola_fifo.front().tipo != Tipo::Escritora ||
           cola_fifo.front().turno != turno) {
        cv_fifo.wait(lk);
    }

    cola_fifo.pop_front();
    esc_act = true;
    turnos_activos.emplace(id_hebra, turno);
    anotar(Tipo::Escritora, Accion::Entra, turno);
    cv_fifo.notify_all();
}

void MonitorRW::salir_escritura_fifo() {
    std::unique_lock<std::mutex> lk(m);
    esc_act = false;
    auto it = turnos_activos.find(id_hebra);
    long turno = it->second;
    turnos_activos.erase(it);
    anotar(Tipo::Escritora, Accion::Sale, turno);
    cv_fifo.notify_all();
}
