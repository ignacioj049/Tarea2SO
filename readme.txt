TAREA 2 - LECTORES Y ESCRITORES
Sistemas Operativos 2026-1

Integrantes: Ignacio Jara, Danitza Avila y Benjamin Diaz
Repositorio: <PEGAR AQUI EL LINK DEL REPOSITORIO>

============================================================
1. REQUISITOS
============================================================
- Linux o WSL (Ubuntu)
- g++ con soporte C++17, make
- python3 (solo para experimentos.sh)

============================================================
2. COMPILAR
============================================================
  make                 genera el ejecutable ./rw
  make rw_tsan         version con ThreadSanitizer (./rw_tsan)
  make test            pruebas del verificador de trazas (./test_verificador)
  make clean           borra los ejecutables

Se compila con: g++ -std=c++17 -O2 -Wall -Wextra -pthread
(sin advertencias).

============================================================
3. EJECUTAR
============================================================
  ./rw <modo> <politica> <L> <E> <K> <dur_lec_us> <dur_esc_us> [notraza]

  modo        cond | atomic
  politica    lectores | escritores | fifo
              (el modo atomic solo admite escritores)
  L           lectoras (>= 1)
  E           escritoras (>= 1), con L + E <= 1000
  K           operaciones por hebra (>= 1)
  dur_lec_us  duracion simulada de una lectura, en microsegundos (>= 0)
  dur_esc_us  duracion simulada de una escritura, en microsegundos (>= 0)
  notraza     opcional; desactiva la traza (solo para mediciones de E2)

Ejemplos:
  ./rw cond escritores 6 2 100 200 500
  ./rw atomic escritores 6 2 100 200 500
  ./rw cond escritores 6 2 100 200 500 notraza

Codigo de salida: 0 = correcto, 1 = parametros invalidos o error al
crear hebras, 2 = ejecucion terminada con alguna verificacion fallida.

Salida: modo, politica, operaciones, version_final y doble_version_final,
inconsistencias, lectores simultaneos, tiempo de pared y de CPU, esperas
promedio y maximo (lectoras y escritoras), y correcto=SI/NO.
- En modo cond con traza: ademas politica_ok=SI/NO y el indicador de
  evidencia.
- En modo atomic: ademas los intentos fallidos por causa (ocupado,
  esc_esperando, cas).

Fragmento de traza para el anexo (solo modo cond con traza):
  RW_FRAGMENTO=1 ./rw cond lectores   8 1 200 1000 100
  RW_FRAGMENTO=1 ./rw cond escritores 6 2 100 200 500
  RW_FRAGMENTO=1 ./rw cond fifo       6 2 100 200 500

============================================================
4. REPRODUCIR LOS RESULTADOS DEL INFORME
============================================================
  bash experimentos.sh

Compila rw y rw_tsan y ejecuta todo con 5 repeticiones por caso (tarda
unos minutos). Deja los resultados en la carpeta resultados/:

  e1_crudo.txt         salida completa de E1 (5 configs x 4 casos x 5 veces)
  e1_tabla.md          resumen de E1 (invariantes, politica_ok, evidencia,
                       intentos fallidos)
  e2_crudo.txt         salida completa de E2 (cond vs atomic, notraza)
  e2_promedios.csv     promedios de E2 sobre 5 ejecuciones
  e2_tabla.md          los mismos promedios en tabla
  fragmento_*.txt      fragmentos de traza de las tres politicas (anexo)
  tsan.txt             salida de ThreadSanitizer

Configuraciones (L E K dur_lec_us dur_esc_us):
  1 1 20 500 500
  6 2 100 200 500
  2 6 100 500 200
  8 8 100 0 0        (en E2 se usa K = 10000)
  8 1 200 1000 100

============================================================
5. ARCHIVOS
============================================================
  rw_common.h/.cpp           interfaz ControlRW, Registro, traza, Politica
  monitor_rw.h/.cpp          Parte I: MonitorRW (3 politicas) y traza
  verificador.h/.cpp         verificador de traza y fragmentos para el anexo
  control_atomico_rw.h/.cpp  Parte II: ControlAtomicoRW (atomicos y CAS)
  rw.cpp                     main, hebras, registro, mediciones y resumen
  test_verificador.cpp       pruebas del verificador (main propio)
  experimentos.sh            reproduce E1, E2, fragmentos y ThreadSanitizer
  resultados/                resultados generados por experimentos.sh
  Makefile                   compilacion

============================================================
6. NOTAS
============================================================
- Los tiempos dependen del equipo; los resultados del informe se
  obtuvieron con experimentos.sh en el equipo de los integrantes.
- ThreadSanitizer ayuda a buscar carreras de datos, pero la ausencia de
  alertas no es una prueba de correccion.
- Una traza sin violaciones muestra que esa ejecucion respeto la
  politica, no que toda ejecucion posible lo haga; el indicador de
  evidencia muestra si la regla llego a ponerse a prueba.
