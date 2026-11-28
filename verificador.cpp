// verificador.cpp -- verificador de la traza de admisión (R6).
#include "verificador.h"

#include <algorithm>
#include <cstdio>

const char* descripcion_evidencia(Politica p) {
    switch (p) {
    case Politica::Lectores:   return "lectoras que entraron mientras habia escritoras pendientes";
    case Politica::Escritores: return "lectoras que pidieron mientras habia escritoras pendientes";
    case Politica::Fifo:       return "lectoras que entraron mientras otra lectora estaba activa";
    }
    return "";
}

namespace {
const char* nombre_tipo(Tipo t)     { return t == Tipo::Lectora ? "Lectora " : "Escritora"; }
const char* nombre_accion(Accion a) {
    switch (a) {
    case Accion::Pide:  return "Pide ";
    case Accion::Entra: return "Entra";
    case Accion::Sale:  return "Sale ";
    }
    return "?";
}
}  // namespace

ResultadoVerificacion verificar_traza(const std::vector<AnotacionTraza>& traza, Politica p) {
    ResultadoVerificacion r;
    const std::size_t MAX_MENSAJES = 20;

    auto violacion = [&](std::size_t i, const std::string& regla) {
        r.ok = false;
        r.violaciones++;
        if (r.mensajes.size() < MAX_MENSAJES)
            r.mensajes.push_back("anotacion #" + std::to_string(i) + ": " + regla);
    };

    long act_lect = 0, act_esc = 0;     // activas: entraron y no han salido
    long pend_lect = 0, pend_esc = 0;   // pendientes: pidieron y no han entrado
    long n_pide = 0, n_entra = 0;       // para FIFO: numeración de Pide y Entra

    for (std::size_t i = 0; i < traza.size(); i++) {
        const AnotacionTraza& a = traza[i];
        const bool lect = (a.tipo == Tipo::Lectora);

        switch (a.accion) {
        case Accion::Pide: {
            if (p == Politica::Fifo && a.turno != n_pide)
                violacion(i, "FIFO: los turnos deben ser consecutivos desde 0 (esperado "
                                 + std::to_string(n_pide) + ", hay " + std::to_string(a.turno) + ")");
            n_pide++;

            if (lect) {
                // Evidencia de Escritores: lectora que pide con escritoras pendientes.
                if (p == Politica::Escritores && pend_esc > 0) {
                    r.evidencia++;
                    if (r.primera_evidencia < 0) r.primera_evidencia = (long)i;
                }
                // Lectores: si pide sin escritora activa, la anotación siguiente es su Entra.
                if (p == Politica::Lectores && act_esc == 0) {
                    bool ok = (i + 1 < traza.size()) && traza[i + 1].hebra == a.hebra &&
                              traza[i + 1].tipo == Tipo::Lectora && traza[i + 1].accion == Accion::Entra;
                    if (!ok)
                        violacion(i, "Lectores: lectora que pide sin escritora activa debe entrar de inmediato");
                }
                pend_lect++;
            } else {
                pend_esc++;
            }
            break;
        }

        case Accion::Entra: {
            // Reglas de todas las políticas.
            if (lect) {
                if (act_esc > 0) violacion(i, "Todas: lectora entra con escritora activa");
            } else {
                if (act_lect > 0 || act_esc > 0)
                    violacion(i, "Todas: escritora entra con lectoras o escritora activas");
            }

            // Reglas propias de cada política.
            switch (p) {
            case Politica::Lectores:
                if (!lect && pend_lect > 0)
                    violacion(i, "Lectores: escritora entra con lectoras pendientes");
                if (lect && pend_esc > 0) {   // evidencia
                    r.evidencia++;
                    if (r.primera_evidencia < 0) r.primera_evidencia = (long)i;
                }
                break;
            case Politica::Escritores:
                if (lect && pend_esc > 0)
                    violacion(i, "Escritores: lectora entra con escritoras pendientes");
                break;
            case Politica::Fifo:
                if (a.turno != n_entra)
                    violacion(i, "FIFO: el " + std::to_string(n_entra) + "-esimo Entra debe tener turno "
                                     + std::to_string(n_entra) + " (hay " + std::to_string(a.turno) + ")");
                if (lect && act_lect > 0) {   // evidencia
                    r.evidencia++;
                    if (r.primera_evidencia < 0) r.primera_evidencia = (long)i;
                }
                break;
            }
            n_entra++;

            // Actualizar el estado (con chequeo de consistencia de la traza).
            long& pend = lect ? pend_lect : pend_esc;
            if (pend == 0) violacion(i, "traza inconsistente: Entra sin Pide previo");
            else pend--;
            if (lect) act_lect++; else act_esc++;
            break;
        }

        case Accion::Sale: {
            long& act = lect ? act_lect : act_esc;
            if (act == 0) violacion(i, "traza inconsistente: Sale sin Entra previo");
            else act--;
            break;
        }
        }
    }

    // Al terminar todas las hebras no debe quedar nadie activo ni pendiente.
    if (act_lect != 0 || act_esc != 0 || pend_lect != 0 || pend_esc != 0)
        violacion(traza.size(), "traza incompleta: quedan solicitudes activas o pendientes al final");

    return r;
}

void imprimir_traza(const std::vector<AnotacionTraza>& traza, std::size_t desde, std::size_t cuantas) {
    std::size_t hasta = std::min(traza.size(), desde + cuantas);
    for (std::size_t i = desde; i < hasta; i++) {
        const AnotacionTraza& a = traza[i];
        std::printf("  #%-6zu hebra=%-4d %s %s turno=%ld\n", i, a.hebra, nombre_tipo(a.tipo),
                    nombre_accion(a.accion), a.turno);
    }
}
