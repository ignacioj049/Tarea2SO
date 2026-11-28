// verificador.h -- verificador de la traza de admisión (R6).
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "rw_common.h"

struct ResultadoVerificacion {
    bool ok = true;                       // politica_ok
    long violaciones = 0;                 // total de reglas incumplidas
    std::vector<std::string> mensajes;    // primeras violaciones: "anotación #N: regla"
    long evidencia = 0;                   // indicador de evidencia (ver descripcion_evidencia)
    long primera_evidencia = -1;          // índice de la primera anotación que cuenta como evidencia
};

// Recorre la traza reconstruyendo lectoras/escritoras activas y pendientes y
// comprueba las reglas de R6 en cada anotación Entra.
ResultadoVerificacion verificar_traza(const std::vector<AnotacionTraza>& traza, Politica p);

// Texto que explica qué cuenta el indicador de evidencia en cada política.
const char* descripcion_evidencia(Politica p);

// Imprime las anotaciones [desde, desde+cuantas) de la traza (para el anexo del informe).
void imprimir_traza(const std::vector<AnotacionTraza>& traza, std::size_t desde, std::size_t cuantas);
