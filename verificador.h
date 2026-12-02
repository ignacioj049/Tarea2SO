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

// Busca en la traza una situación que muestre la regla de la política en acción
// e imprime solo las anotaciones que la demuestran (para el anexo del informe):
//   Lectores  : escritora pide; lectora entra por delante; la escritora entra después.
//   Escritores: escritora espera; lectora pide; entra la escritora; entra la lectora.
//   FIFO      : lectora activa; escritora pide y espera; lectora posterior pide;
//               la escritora entra y sale; recién entonces entra la lectora posterior.
// Devuelve false (sin imprimir nada) si la ejecución no ofreció esa situación.
bool imprimir_fragmento_regla(const std::vector<AnotacionTraza>& traza, Politica p);
