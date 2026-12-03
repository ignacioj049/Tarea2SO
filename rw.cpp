// rw.cpp -- Tarea 2: lectores y escritores.
// Uso: ./rw <modo> <politica> <L> <E> <K> <dur_lec_us> <dur_esc_us> [notraza]
//
// Este archivo contiene todo lo común a ambas implementaciones: validación de
// parámetros (R1), creación de hebras, registro compartido e invariantes (R2),
// contadores de diagnóstico, mediciones (E2) y el resumen final.
//
// Integración de la Parte II: si existe "control_atomico_rw.h" (clase
// ControlAtomicoRW con constructor sin argumentos, derivada de ControlRW), el
// modo `atomic` queda habilitado automáticamente.

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include "monitor_rw.h"
#include "rw_common.h"
#include "verificador.h"

#if __has_include("control_atomico_rw.h")
#include "control_atomico_rw.h"
#define HAY_ATOMICO 1
#endif

using Reloj = std::chrono::steady_clock;

// Definiciones de las variables thread_local declaradas en rw_common.h.
// Estan aqui (y no en un .cpp aparte) para que el programa compile con el
// comando del enunciado: rw.cpp monitor_rw.cpp control_atomico_rw.cpp verificador.cpp
thread_local int id_hebra = -1;
thread_local IntentosFallidos fallos_hebra;

namespace {

// Estado compartido por las hebras
struct Compartido {
    Registro reg;                      // solo se accede dentro del intervalo admitido
    ControlRW* ctrl = nullptr;
    long K = 0;
    long dur_lec_us = 0;
    long dur_esc_us = 0;

    // Contadores de diagnóstico (R2): std::atomic, separados del estado con que
    // las clases deciden la admisión.
    std::atomic<int> lect_diag{0};              // lectoras dentro del intervalo
    std::atomic<int> esc_diag{0};               // escritoras dentro del intervalo
    std::atomic<int> max_lect{0};               // máximo de lectoras simultáneas
    std::atomic<long> violaciones_exclusion{0}; // coincidencias prohibidas observadas
};

// Estadísticas locales por hebra (se suman después de los join()). alignas evita
// falso compartimiento entre hebras.
struct alignas(64) EstadisticasHebra {
    long long espera_total_ns = 0;   // suma de esperas de entrar_*()
    long long espera_max_ns = 0;
    long ops = 0;
    long inconsistencias = 0;        // solo lectoras
    IntentosFallidos fallos;         // solo versión atómica (R10)
};

void pausa(long us) {
    if (us > 0) std::this_thread::sleep_for(std::chrono::microseconds(us));
}

void registrar_espera(EstadisticasHebra& e, Reloj::duration d) {
    long long ns = std::chrono::duration_cast<std::chrono::nanoseconds>(d).count();
    e.espera_total_ns += ns;
    if (ns > e.espera_max_ns) e.espera_max_ns = ns;
}

// Máximo atómico (solo diagnóstico, fuera de las clases de sincronización).
void actualizar_max(std::atomic<int>& maximo, int valor) {
    int actual = maximo.load();
    while (valor > actual && !maximo.compare_exchange_weak(actual, valor)) {
    }
}

// Hebras
void hebra_lectora(Compartido& c, int id, EstadisticasHebra& e) {
    id_hebra = id;
    for (long k = 0; k < c.K; k++) {
        auto t0 = Reloj::now();
        c.ctrl->entrar_lectura();
        registrar_espera(e, Reloj::now() - t0);

        // Diagnóstico: después de entrar. Con seq_cst, si una lectora y una
        // escritora coinciden, al menos una de las dos lo observa.
        int n = c.lect_diag.fetch_add(1) + 1;
        actualizar_max(c.max_lect, n);
        if (c.esc_diag.load() != 0) c.violaciones_exclusion.fetch_add(1);

        // Se lee version, se simula el trabajo y luego doble_version: si una
        // escritora entrara a mitad de lectura, se detectaría una inconsistencia.
        long v = c.reg.version;
        pausa(c.dur_lec_us);
        long d = c.reg.doble_version;
        if (d != 2 * v) e.inconsistencias++;

        c.lect_diag.fetch_sub(1);       // antes de salir
        c.ctrl->salir_lectura();
        e.ops++;
    }
    e.fallos = fallos_hebra;            // contadores de la versión atómica (R10)
}

void hebra_escritora(Compartido& c, int id, EstadisticasHebra& e) {
    id_hebra = id;
    for (long k = 0; k < c.K; k++) {
        auto t0 = Reloj::now();
        c.ctrl->entrar_escritura();
        registrar_espera(e, Reloj::now() - t0);

        int previas = c.esc_diag.fetch_add(1);
        if (previas != 0 || c.lect_diag.load() != 0) c.violaciones_exclusion.fetch_add(1);

        // version++ ; trabajo simulado ; doble_version = 2*version.
        // La pausa entre ambas escrituras deja el registro "a medias" mientras
        // dura la escritura, de modo que una lectora indebida lo vería roto.
        c.reg.version++;
        pausa(c.dur_esc_us);
        c.reg.doble_version = 2 * c.reg.version;

        c.esc_diag.fetch_sub(1);        // antes de salir
        c.ctrl->salir_escritura();
        e.ops++;
    }
    e.fallos = fallos_hebra;
}

// Utilidades de la línea de comandos
bool leer_long(const char* s, long& out) {
    if (!s || !*s) return false;
    char* fin = nullptr;
    errno = 0;
    long v = std::strtol(s, &fin, 10);
    if (errno != 0 || *fin != '\0') return false;
    out = v;
    return true;
}

void uso(const char* prog) {
    std::fprintf(stderr,
                 "Uso: %s <modo> <politica> <L> <E> <K> <dur_lec_us> <dur_esc_us> [notraza]\n"
                 "  modo    : cond | atomic\n"
                 "  politica: lectores | escritores | fifo   (atomic solo admite escritores)\n"
                 "  L, E    : lectoras y escritoras (>= 1, L+E <= 1000)\n"
                 "  K       : operaciones por hebra (>= 1)\n"
                 "  dur_*   : duracion simulada en microsegundos (>= 0)\n"
                 "  notraza : desactiva la traza (solo modo cond)\n",
                 prog);
}

double cpu_proceso_ms() {
    timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}

double ms(Reloj::duration d) {
    return std::chrono::duration<double, std::milli>(d).count();
}

}  // namespace

// ===========================================================================
int main(int argc, char** argv) {
    if (argc != 8 && argc != 9) {
        uso(argv[0]);
        return 1;
    }

    // ---- Validación de parámetros (R1) ------------------------------------
    std::string modo = argv[1];
    std::string pol_str = argv[2];
    long L, E, K, dur_lec, dur_esc;
    if (!leer_long(argv[3], L) || !leer_long(argv[4], E) || !leer_long(argv[5], K) ||
        !leer_long(argv[6], dur_lec) || !leer_long(argv[7], dur_esc)) {
        std::fprintf(stderr, "Error: L, E, K y las duraciones deben ser enteros.\n");
        uso(argv[0]);
        return 1;
    }

    bool con_traza = true;
    if (argc == 9) {
        if (std::strcmp(argv[8], "notraza") != 0) {
            std::fprintf(stderr, "Error: el octavo parametro solo puede ser 'notraza'.\n");
            return 1;
        }
        con_traza = false;
    }

    if (modo != "cond" && modo != "atomic") {
        std::fprintf(stderr, "Error: modo '%s' invalido (cond | atomic).\n", modo.c_str());
        return 1;
    }
    Politica pol;
    if (pol_str == "lectores")        pol = Politica::Lectores;
    else if (pol_str == "escritores") pol = Politica::Escritores;
    else if (pol_str == "fifo")       pol = Politica::Fifo;
    else {
        std::fprintf(stderr, "Error: politica '%s' invalida (lectores | escritores | fifo).\n",
                     pol_str.c_str());
        return 1;
    }
    if (modo == "atomic" && pol != Politica::Escritores) {
        std::fprintf(stderr, "Error: el modo atomic solo implementa la politica 'escritores'.\n");
        return 1;
    }
#ifndef HAY_ATOMICO
    if (modo == "atomic") {
        std::fprintf(stderr, "Error: este build no incluye control_atomico_rw (Parte II).\n");
        return 1;
    }
#endif
    if (L < 1 || E < 1 || K < 1 || dur_lec < 0 || dur_esc < 0 || L + E > 1000) {
        std::fprintf(stderr, "Error: se exige L>=1, E>=1, L+E<=1000, K>=1 y duraciones>=0.\n");
        return 1;
    }
    // 2*E*K y (L+E)*K deben caber en un long.
    if (K > LONG_MAX / (2 * E) || K > LONG_MAX / (L + E)) {
        std::fprintf(stderr, "Error: 2*E*K o (L+E)*K no caben en un long.\n");
        return 1;
    }

    // ---- Creación de la implementación ------------------------------------
    std::unique_ptr<ControlRW> ctrl;
    MonitorRW* monitor = nullptr;   // para pedir la traza al final
    if (modo == "cond") {
        auto mon = std::make_unique<MonitorRW>(pol, con_traza);
        monitor = mon.get();
        ctrl = std::move(mon);
    } else {
#ifdef HAY_ATOMICO
        ctrl = std::make_unique<ControlAtomicoRW>();
#endif
    }

    Compartido comp;
    comp.ctrl = ctrl.get();
    comp.K = K;
    comp.dur_lec_us = dur_lec;
    comp.dur_esc_us = dur_esc;

    const int total = (int)(L + E);
    std::vector<EstadisticasHebra> est(total);
    std::vector<std::thread> hebras;
    hebras.reserve(total);

    // ---- Región de medición: desde antes de crear hebras hasta tras los join() ----
    const auto t_ini = Reloj::now();
    const double cpu_ini = cpu_proceso_ms();

    bool error_creacion = false;
    for (int i = 0; i < total; i++) {
        try {
            if (i < L) hebras.emplace_back(hebra_lectora, std::ref(comp), i, std::ref(est[i]));
            else       hebras.emplace_back(hebra_escritora, std::ref(comp), i, std::ref(est[i]));
        } catch (const std::system_error& ex) {
            std::fprintf(stderr, "Error: no se pudo crear la hebra %d (%s). "
                                 "Esperando a las %zu ya creadas.\n", i, ex.what(), hebras.size());
            error_creacion = true;
            break;
        }
    }
    const auto t_creadas = Reloj::now();

    for (auto& h : hebras) h.join();

    const auto t_fin = Reloj::now();
    const double cpu_fin = cpu_proceso_ms();
    if (error_creacion) return 1;

    // ---- Sumar resultados --------------------------------------------------
    long long esp_lect_tot = 0, esp_lect_max = 0, esp_esc_tot = 0, esp_esc_max = 0;
    long ops_lect = 0, ops_esc = 0, inconsistencias = 0;
    IntentosFallidos fallos;
    for (int i = 0; i < total; i++) {
        const EstadisticasHebra& e = est[i];
        if (i < L) {
            esp_lect_tot += e.espera_total_ns;
            esp_lect_max = std::max(esp_lect_max, e.espera_max_ns);
            ops_lect += e.ops;
            inconsistencias += e.inconsistencias;
        } else {
            esp_esc_tot += e.espera_total_ns;
            esp_esc_max = std::max(esp_esc_max, e.espera_max_ns);
            ops_esc += e.ops;
        }
        fallos.ocupado += e.fallos.ocupado;
        fallos.esc_esperando += e.fallos.esc_esperando;
        fallos.cas += e.fallos.cas;
    }

    const long esperado_ver = E * K;
    const bool correcto = comp.reg.version == esperado_ver &&
                          comp.reg.doble_version == 2 * esperado_ver && inconsistencias == 0 &&
                          comp.violaciones_exclusion.load() == 0 && ops_lect == L * K &&
                          ops_esc == E * K;

    // ---- Resumen -------------------------------------------------------------
    std::printf("modo=%s politica=%s L=%ld E=%ld K=%ld dur_lec_us=%ld dur_esc_us=%ld traza=%s\n",
                modo.c_str(), pol_str.c_str(), L, E, K, dur_lec, dur_esc,
                (modo == "cond" && con_traza) ? "SI" : "NO");
    std::printf("operaciones: lecturas=%ld escrituras=%ld\n", ops_lect, ops_esc);
    std::printf("version_final=%ld (esperado %ld) doble_version_final=%ld (esperado %ld)\n",
                comp.reg.version, esperado_ver, comp.reg.doble_version, 2 * esperado_ver);
    std::printf("inconsistencias=%ld violaciones_exclusion=%ld\n", inconsistencias,
                comp.violaciones_exclusion.load());
    std::printf("lectores_simultaneos_max=%d\n", comp.max_lect.load());
    std::printf("tiempo_pared_ms=%.3f tiempo_cpu_ms=%.3f (creacion_hebras_ms=%.3f)\n",
                ms(t_fin - t_ini), cpu_fin - cpu_ini, ms(t_creadas - t_ini));
    std::printf("espera_lectoras_us: prom=%.2f max=%.2f\n",
                ops_lect ? esp_lect_tot / 1e3 / ops_lect : 0.0, esp_lect_max / 1e3);
    std::printf("espera_escritoras_us: prom=%.2f max=%.2f\n",
                ops_esc ? esp_esc_tot / 1e3 / ops_esc : 0.0, esp_esc_max / 1e3);

    if (modo == "atomic") {
        std::printf("intentos_fallidos: ocupado=%ld esc_esperando=%ld cas=%ld\n", fallos.ocupado,
                    fallos.esc_esperando, fallos.cas);
    }

    if (modo == "cond" && con_traza) {
        std::vector<AnotacionTraza> traza = monitor->obtener_traza();
        ResultadoVerificacion r = verificar_traza(traza, pol);
        std::printf("anotaciones_traza=%zu\n", traza.size());
        std::printf("politica_ok=%s evidencia=%ld  (%s)\n", r.ok ? "SI" : "NO", r.evidencia,
                    descripcion_evidencia(pol));
        for (const auto& msg : r.mensajes) std::printf("  VIOLACION %s\n", msg.c_str());
        if (r.violaciones > (long)r.mensajes.size())
            std::printf("  ... y %ld violaciones mas\n", r.violaciones - (long)r.mensajes.size());

        // Para el anexo del informe: RW_FRAGMENTO=1 ./rw cond ... imprime un
        // fragmento de la traza alrededor de la primera evidencia de la regla.
        const char* frag = std::getenv("RW_FRAGMENTO");
        if (frag && *frag == '1') {
            if (!imprimir_fragmento_regla(traza, pol)) {
                // La ejecucion no ofrecio la situacion buscada: se muestra el inicio de la traza.
                std::printf("fragmento de traza: esta ejecucion no mostro la regla en accion "
                            "(prueba con mas lectoras/escritoras o duraciones mayores); primeras anotaciones:\n");
                imprimir_traza(traza, 0, 14);
            }
        }
    }

    std::printf("correcto=%s\n", correcto ? "SI" : "NO");
    return correcto ? 0 : 2;
}
