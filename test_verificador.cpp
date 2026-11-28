// test_verificador.cpp -- pruebas del verificador con trazas escritas a mano.
// Se compila como ejecutable separado (make test_verificador).
#include <cstdio>
#include <vector>

#include "verificador.h"

using V = std::vector<AnotacionTraza>;
static const Tipo L = Tipo::Lectora, W = Tipo::Escritora;
static const Accion P = Accion::Pide, E = Accion::Entra, S = Accion::Sale;

static int fallos = 0;
static void caso(const char* nombre, const V& t, Politica p, bool ok_esperado) {
    ResultadoVerificacion r = verificar_traza(t, p);
    bool bien = (r.ok == ok_esperado);
    std::printf("[%s] %s (politica_ok=%s, evidencia=%ld)\n", bien ? "OK " : "MAL", nombre,
                r.ok ? "SI" : "NO", r.evidencia);
    for (auto& m : r.mensajes) std::printf("       %s\n", m.c_str());
    if (!bien) fallos++;
}

int main() {
    // ---- Todas las politicas -------------------------------------------------
    caso("Todas: lectora entra con escritora activa",
         {{1, W, P, -1}, {1, W, E, -1}, {0, L, P, -1}, {0, L, E, -1}, {0, L, S, -1}, {1, W, S, -1}},
         Politica::Escritores, false);
    caso("Todas: escritora entra con lectora activa",
         {{0, L, P, -1}, {0, L, E, -1}, {1, W, P, -1}, {1, W, E, -1}, {1, W, S, -1}, {0, L, S, -1}},
         Politica::Lectores, false);
    caso("Todas: dos escritoras a la vez",
         {{1, W, P, -1}, {1, W, E, -1}, {2, W, P, -1}, {2, W, E, -1}, {2, W, S, -1}, {1, W, S, -1}},
         Politica::Escritores, false);

    // ---- Lectores --------------------------------------------------------------
    caso("Lectores valida: lectora pasa por delante de escritora pendiente",
         {{0, L, P, -1}, {0, L, E, -1}, {1, W, P, -1}, {2, L, P, -1}, {2, L, E, -1},
          {0, L, S, -1}, {2, L, S, -1}, {1, W, E, -1}, {1, W, S, -1}},
         Politica::Lectores, true);
    caso("Lectores: escritora entra con lectora pendiente",
         {{3, W, P, -1}, {3, W, E, -1}, {0, L, P, -1}, {3, W, S, -1}, {1, W, P, -1},
          {1, W, E, -1}, {1, W, S, -1}, {0, L, E, -1}, {0, L, S, -1}},
         Politica::Lectores, false);
    caso("Lectores: lectora pide sin escritora activa y no entra de inmediato",
         {{0, L, P, -1}, {1, W, P, -1}, {0, L, E, -1}, {0, L, S, -1}, {1, W, E, -1}, {1, W, S, -1}},
         Politica::Lectores, false);

    // ---- Escritores ------------------------------------------------------------
    caso("Escritores valida: lectora pide con escritora pendiente y entra despues",
         {{0, L, P, -1}, {0, L, E, -1}, {1, W, P, -1}, {2, L, P, -1}, {0, L, S, -1},
          {1, W, E, -1}, {1, W, S, -1}, {2, L, E, -1}, {2, L, S, -1}},
         Politica::Escritores, true);
    caso("Escritores: lectora entra con escritora pendiente",
         {{0, L, P, -1}, {0, L, E, -1}, {1, W, P, -1}, {2, L, P, -1}, {2, L, E, -1},
          {0, L, S, -1}, {2, L, S, -1}, {1, W, E, -1}, {1, W, S, -1}},
         Politica::Escritores, false);

    // ---- FIFO ------------------------------------------------------------------
    caso("FIFO valida: dos lectoras juntas, luego escritora, luego lectora",
         {{0, L, P, 0}, {0, L, E, 0}, {1, L, P, 1}, {1, L, E, 1}, {2, W, P, 2}, {3, L, P, 3},
          {0, L, S, -1}, {1, L, S, -1}, {2, W, E, 2}, {2, W, S, -1}, {3, L, E, 3}, {3, L, S, -1}},
         Politica::Fifo, true);
    caso("FIFO: lectora de turno posterior se adelanta a escritora",
         {{0, L, P, 0}, {0, L, E, 0}, {2, W, P, 1}, {3, L, P, 2}, {3, L, E, 2}, {3, L, S, -1},
          {0, L, S, -1}, {2, W, E, 1}, {2, W, S, -1}},
         Politica::Fifo, false);
    caso("FIFO: turnos no consecutivos",
         {{0, L, P, 0}, {1, L, P, 2}, {0, L, E, 0}, {1, L, E, 2}, {0, L, S, -1}, {1, L, S, -1}},
         Politica::Fifo, false);

    std::printf(fallos == 0 ? "\nTodas las pruebas del verificador pasaron.\n"
                            : "\n%d prueba(s) fallaron.\n", fallos);
    return fallos == 0 ? 0 : 1;
}
