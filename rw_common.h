// rw_common.h -- Tipos e interfaz compartidos por TODAS las partes de la tarea.
// Si alguien necesita cambiar algo de este archivo, avisar al grupo.
#pragma once

#include <vector>

// ---------------------------------------------------------------------------
// Políticas de prioridad (R1). La versión atómica solo usa Escritores.
// ---------------------------------------------------------------------------
enum class Politica { Lectores, Escritores, Fifo };

// ---------------------------------------------------------------------------
// Interfaz común (Sección 1 del enunciado)
// ---------------------------------------------------------------------------
class ControlRW {
public:
    virtual ~ControlRW() = default;
    virtual void entrar_lectura() = 0;
    virtual void salir_lectura() = 0;
    virtual void entrar_escritura() = 0;
    virtual void salir_escritura() = 0;
};

// ---------------------------------------------------------------------------
// Registro compartido (R2). Se accede SOLO dentro del intervalo admitido.
// ---------------------------------------------------------------------------
struct Registro {
    long version = 0;
    long doble_version = 0;
};

// ---------------------------------------------------------------------------
// Traza de admisión (R6)
// ---------------------------------------------------------------------------
enum class Tipo { Lectora, Escritora };
enum class Accion { Pide, Entra, Sale };

struct AnotacionTraza {
    int hebra;    // identificador lógico de la hebra
    Tipo tipo;
    Accion accion;
    long turno;   // turno FIFO; -1 en las otras políticas
};

// Identificador lógico de la hebra actual. Cada hebra lo asigna al comenzar
// (lectoras: 0..L-1, escritoras: L..L+E-1). El monitor lo lee al anotar.
// (definida en rw.cpp)
extern thread_local int id_hebra;

// ---------------------------------------------------------------------------
// Contadores de intentos de admisión fallidos (R10) -- PARA LA PARTE II.
// ControlAtomicoRW debe incrementar estos contadores thread_local; al terminar,
// cada hebra de rw.cpp los copia a su estructura de estadísticas y rw.cpp los
// suma después de los join(). El monitor no los usa (quedan en cero).
// Si en un intento se cumple más de una causa, contarlo como "ocupado".
// ---------------------------------------------------------------------------
struct IntentosFallidos {
    long ocupado = 0;        // escritora activa o (para escritora) lectoras activas
    long esc_esperando = 0;  // solo lectoras: había escritoras esperando
    long cas = 0;            // CAS fallido (otra hebra cambió la palabra o fallo espurio)
};
// (definida en rw.cpp)
extern thread_local IntentosFallidos fallos_hebra;
