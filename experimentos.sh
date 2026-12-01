#!/usr/bin/env bash
# experimentos.sh -- E1, E2, fragmentos de traza (anexo) y ThreadSanitizer.
# Uso (desde la carpeta del repo):  bash experimentos.sh
# Genera la carpeta resultados/ con todo lo necesario para el informe.
set -u
mkdir -p resultados
make rw rw_tsan >/dev/null || { echo "Error al compilar"; exit 1; }
N=5

# ---------- E1: correccion y prioridades (con traza) ----------
# 5 configuraciones x 4 casos (cond: lectores/escritores/fifo; atomic: escritores) x N ejecuciones.
CONFIGS_E1=("1 1 20 500 500" "6 2 100 200 500" "2 6 100 500 200" "8 8 100 0 0" "8 1 200 1000 100")
RAW1=resultados/e1_crudo.txt; : > "$RAW1"
for cfg in "${CONFIGS_E1[@]}"; do
  for caso in "cond lectores" "cond escritores" "cond fifo" "atomic escritores"; do
    for i in $(seq 1 $N); do
      echo "### cfg=[$cfg] caso=$caso run=$i" >> "$RAW1"
      ./rw $caso $cfg >> "$RAW1"
    done
  done
done

python3 - <<'PY'
import re, collections
raw = open("resultados/e1_crudo.txt").read().split("### ")[1:]
acc = collections.OrderedDict()
for blk in raw:
    head, body = blk.split("\n", 1)
    cfg = re.search(r"cfg=\[(.*?)\]", head).group(1)
    caso = re.search(r"caso=(.*?) run=", head).group(1)
    g = lambda p: re.search(p, body)
    vf = g(r"version_final=(\d+) \(esperado (\d+)\) doble_version_final=(\d+) \(esperado (\d+)\)")
    inv = g(r"inconsistencias=(\d+) violaciones_exclusion=(\d+)")
    d = dict(
        valores=int(vf.group(1)==vf.group(2) and vf.group(3)==vf.group(4)),
        incons=int(inv.group(1)), viol=int(inv.group(2)),
        maxl=int(g(r"lectores_simultaneos_max=(\d+)").group(1)),
        ok=int("correcto=SI" in body))
    po = g(r"politica_ok=(SI|NO) evidencia=(\d+)")
    d["pol"] = (po.group(1)=="SI") if po else None
    d["evid"] = int(po.group(2)) if po else None
    f = g(r"intentos_fallidos: ocupado=(\d+) esc_esperando=(\d+) cas=(\d+)")
    d["fall"] = tuple(map(int, f.groups())) if f else None
    acc.setdefault((cfg, caso), []).append(d)
out = ["| Config (L E K dl de) | Caso | Correcto | Valores finales OK | Inconsist. (suma) | Viol. exclusion (suma) | Max lect | politica_ok | Evidencia (min/prom/max) | Fallos prom ocupado/esc_esp/cas |",
       "|---|---|---|---|---|---|---|---|---|---|"]
for (cfg, caso), ds in acc.items():
    n = len(ds)
    if ds[0]["pol"] is not None:
        pol = f"{sum(1 for x in ds if x['pol'])}/{n}"
        ev = [x["evid"] for x in ds]
        evs = f"{min(ev)}/{sum(ev)/n:.1f}/{max(ev)}"
    else:
        pol, evs = "-", "-"
    if ds[0]["fall"] is not None:
        fs = "/".join(f"{sum(x['fall'][i] for x in ds)/n:.0f}" for i in range(3))
    else:
        fs = "-"
    out.append(f"| {cfg} | {caso} | {sum(x['ok'] for x in ds)}/{n} | {sum(x['valores'] for x in ds)}/{n} | "
               f"{sum(x['incons'] for x in ds)} | {sum(x['viol'] for x in ds)} | {max(x['maxl'] for x in ds)} | {pol} | {evs} | {fs} |")
open("resultados/e1_tabla.md", "w").write("\n".join(out) + "\n")
print("\n".join(out))
PY

# ---------- E2: escritores, cond vs atomic, notraza ----------
# L E K dur_lec dur_esc  (K=10000 solo en la config sin pausas, como pide el enunciado)
CONFIGS=("1 1 20 500 500" "6 2 100 200 500" "2 6 100 500 200" "8 8 10000 0 0" "8 1 200 1000 100")
RAW=resultados/e2_crudo.txt; : > "$RAW"
for cfg in "${CONFIGS[@]}"; do
  for modo in cond atomic; do
    for i in $(seq 1 $N); do
      echo "### cfg=[$cfg] modo=$modo run=$i" >> "$RAW"
      ./rw $modo escritores $cfg notraza >> "$RAW"
    done
  done
done

# Promedia las 5 ejecuciones por (config, modo) y escribe CSV + tabla markdown
python3 - <<'PY'
import re, collections, csv
raw = open("resultados/e2_crudo.txt").read().split("### ")[1:]
acc = collections.OrderedDict()
for blk in raw:
    head, body = blk.split("\n", 1)
    cfg = re.search(r"cfg=\[(.*?)\]", head).group(1)
    modo = re.search(r"modo=(\w+)", head).group(1)
    g = lambda p: float(re.search(p, body).group(1))
    d = dict(
        pared=g(r"tiempo_pared_ms=([\d.]+)"), cpu=g(r"tiempo_cpu_ms=([\d.]+)"),
        el_p=g(r"espera_lectoras_us: prom=([\d.]+)"), el_m=g(r"espera_lectoras_us: prom=[\d.]+ max=([\d.]+)"),
        ee_p=g(r"espera_escritoras_us: prom=([\d.]+)"), ee_m=g(r"espera_escritoras_us: prom=[\d.]+ max=([\d.]+)"),
        maxl=g(r"lectores_simultaneos_max=(\d+)"),
        ok=1 if "correcto=SI" in body else 0)
    m = re.search(r"intentos_fallidos: ocupado=(\d+) esc_esperando=(\d+) cas=(\d+)", body)
    d["f_oc"], d["f_ee"], d["f_cas"] = (map(float, m.groups()) if m else (0, 0, 0))
    acc.setdefault((cfg, modo), []).append(d)
cols = ["pared","cpu","el_p","el_m","ee_p","ee_m","maxl","f_oc","f_ee","f_cas"]
rows = []
for (cfg, modo), ds in acc.items():
    avg = {c: sum(x[c] for x in ds)/len(ds) for c in cols}
    rows.append((cfg, modo, len(ds), sum(x["ok"] for x in ds), avg))
with open("resultados/e2_promedios.csv", "w", newline="") as f:
    w = csv.writer(f); w.writerow(["config(L E K dl de)","modo","n","correctas"]+cols)
    for cfg, modo, n, ok, a in rows:
        w.writerow([cfg, modo, n, ok]+[f"{a[c]:.2f}" for c in cols])
with open("resultados/e2_tabla.md", "w") as f:
    f.write("| Config (L E K dl de) | Modo | Pared ms | CPU ms | Espera lect prom/max us | Espera esc prom/max us | Max lect | Fallos ocupado/esc_esp/cas |\n|---|---|---|---|---|---|---|---|\n")
    for cfg, modo, n, ok, a in rows:
        fall = f"{a['f_oc']:.0f}/{a['f_ee']:.0f}/{a['f_cas']:.0f}" if modo == "atomic" else "-"
        f.write(f"| {cfg} | {modo} | {a['pared']:.2f} | {a['cpu']:.2f} | {a['el_p']:.1f} / {a['el_m']:.1f} | {a['ee_p']:.1f} / {a['ee_m']:.1f} | {a['maxl']:.1f} | {fall} |\n")
print(open("resultados/e2_tabla.md").read())
PY

# ---------- Fragmentos de traza (uno por politica, con traza activa) ----------
# Se usan configs con varias lectoras/escritoras para que la regla se ponga a prueba.
RW_FRAGMENTO=1 ./rw cond lectores   8 1 200 1000 100 > resultados/fragmento_lectores.txt
RW_FRAGMENTO=1 ./rw cond escritores 6 2 100 200 500  > resultados/fragmento_escritores.txt
RW_FRAGMENTO=1 ./rw cond fifo       6 2 100 200 500  > resultados/fragmento_fifo.txt
echo "Fragmentos en resultados/fragmento_*.txt"

# ---------- ThreadSanitizer ----------
# Cargas chicas: TSan hace todo ~5-15x mas lento y no hace falta K grande.
: > resultados/tsan.txt
for cmd in "cond lectores 6 2 50 100 100" "cond escritores 6 2 50 100 100" "cond fifo 6 2 50 100 100" \
           "atomic escritores 6 2 50 100 100" "atomic escritores 8 8 500 0 0 notraza"; do
  echo "##### ./rw_tsan $cmd" >> resultados/tsan.txt
  ./rw_tsan $cmd >> resultados/tsan.txt 2>&1
  echo "exit=$?" >> resultados/tsan.txt
done
echo "TSan: $(grep -c 'WARNING: ThreadSanitizer' resultados/tsan.txt) advertencias (ver resultados/tsan.txt)"