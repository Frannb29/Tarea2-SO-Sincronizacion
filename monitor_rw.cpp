// MOCK de MonitorRW
// exclusion mutua correcta, pero solo prioridad de escritores, ignora 'politica'
#include "monitor_rw.h"

MonitorRW::MonitorRW(Politica p) : politica(p) {}

void MonitorRW::anotar(Tipo t, Accion a, long turno) {
    if (traza_activa) traza.push_back({id_hebra, t, a, turno});
}
void MonitorRW::activar_traza(bool b) { std::lock_guard<std::mutex> g(m); traza_activa = b; }
std::vector<AnotacionTraza> MonitorRW::obtener_traza() { std::lock_guard<std::mutex> g(m); return traza; }

void MonitorRW::entrar_lectura() {
    std::unique_lock<std::mutex> lk(m);
    long turno = -1;
    if (politica == Politica::Fifo) {
        turno = siguiente_turno++;
        anotar(Tipo::Lectora, Accion::Pide, turno);
        cv.wait(lk, [&] { return turno == turno_actual && !esc_act; });
    } else {
        anotar(Tipo::Lectora, Accion::Pide);
        while (esc_act || esc_esp > 0) cv.wait(lk);
    }
    lect_act++;
    if (politica == Politica::Fifo) {
        turnos_activos.emplace(id_hebra, turno);
        ++turno_actual;
        anotar(Tipo::Lectora, Accion::Entra, turno);
        cv.notify_all();
    } else {
        anotar(Tipo::Lectora, Accion::Entra);
    }
}
void MonitorRW::salir_lectura() {
    std::unique_lock<std::mutex> lk(m);
    lect_act--;
    if (politica == Politica::Fifo) {
        auto it = turnos_activos.find(id_hebra);
        long turno = it->second;
        turnos_activos.erase(it);
        anotar(Tipo::Lectora, Accion::Sale, turno);
    } else {
        anotar(Tipo::Lectora, Accion::Sale);
    }
    cv.notify_all();
}
void MonitorRW::entrar_escritura() {
    std::unique_lock<std::mutex> lk(m);
    long turno = -1;
    if (politica == Politica::Fifo) {
        turno = siguiente_turno++;
        anotar(Tipo::Escritora, Accion::Pide, turno);
        cv.wait(lk, [&] { return turno == turno_actual && !esc_act && lect_act == 0; });
        ++turno_actual;
        esc_act = true;
        turnos_activos.emplace(id_hebra, turno);
        anotar(Tipo::Escritora, Accion::Entra, turno);
    } else {
        anotar(Tipo::Escritora, Accion::Pide);
        esc_esp++;
        while (esc_act || lect_act > 0) cv.wait(lk);
        esc_esp--; esc_act = true;
        anotar(Tipo::Escritora, Accion::Entra);
    }
}
void MonitorRW::salir_escritura() {
    std::unique_lock<std::mutex> lk(m);
    esc_act = false;
    if (politica == Politica::Fifo) {
        auto it = turnos_activos.find(id_hebra);
        long turno = it->second;
        turnos_activos.erase(it);
        anotar(Tipo::Escritora, Accion::Sale, turno);
    } else {
        anotar(Tipo::Escritora, Accion::Sale);
    }
    cv.notify_all();
}