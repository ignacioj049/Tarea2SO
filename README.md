# Tarea 2 - Lectores y escritores

**Ignacio Jara, Danitza Ávila y Benjamín Díaz**

## Compilar

```bash
make                 # genera ./rw
make rw_tsan         # versión con ThreadSanitizer (no prueba corrección)
make test            # pruebas del verificador de trazas (ejecutable separado)
make clean
```

## Ejecutar

```bash
./rw <modo> <politica> <L> <E> <K> <dur_lec_us> <dur_esc_us> [notraza]
```

| Parámetro  | Valores                                                         |
|------------|-----------------------------------------------------------------|
| `modo`     | `cond` \| `atomic`                                              |
| `politica` | `lectores` \| `escritores` \| `fifo` (`atomic` solo admite `escritores`) |

### Ejemplos

```bash
./rw cond escritores 6 2 100 200 500
./rw atomic escritores 6 2 100 200 500          # requiere la Parte II
./rw cond escritores 6 2 100 200 500 notraza
```

### Fragmento de traza para el anexo del informe

Solo disponible en modo `cond` con traza:

```bash
RW_FRAGMENTO=1 ./rw cond escritores 6 2 20 200 500
```

## Archivos

| Archivo                  | Descripción                                                                                                          |
|--------------------------|----------------------------------------------------------------------------------------------------------------------|
| `rw_common.h/.cpp`       | Interfaz `ControlRW`, `Registro`, traza, `Politica`, `id_hebra`, `fallos_hebra` (contadores de la Parte II). **[COMPARTIDO]** |
| `monitor_rw.h/.cpp`      | Parte I: `MonitorRW` (3 políticas, traza).                                                                           |
| `verificador.h/.cpp`     | Verificador de traza (R6) e impresión de fragmentos.                                                                 |
| `rw.cpp`                 | `main`: parámetros, hebras, registro, diagnóstico, mediciones.                                                       |
| `test_verificador.cpp`   | Pruebas del verificador con trazas escritas a mano.                                                                  |
| `control_atomico_rw.*`   | Parte II (`ControlAtomicoRW`). Si existen, el Makefile y `rw.cpp` los incluyen automáticamente y habilitan el modo `atomic`. |

## Contrato para la Parte II (`ControlAtomicoRW`)

- **Archivos:** `control_atomico_rw.h` y `control_atomico_rw.cpp`.
- `class ControlAtomicoRW : public ControlRW`, constructor **sin argumentos**.
- Incrementar los contadores `thread_local` `fallos_hebra` (`rw_common.h`):
  `.ocupado`, `.esc_esperando`, `.cas` (ver R10). `rw.cpp` los suma tras los `join()`.
- No usar `id_hebra` ni traza (la versión atómica no tiene traza).