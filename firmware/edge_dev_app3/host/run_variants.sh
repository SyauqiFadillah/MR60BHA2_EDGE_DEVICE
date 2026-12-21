#!/bin/sh
# Jalankan varian pipeline C di P01-P10 (replay) lalu nilai terhadap Python V2 dan kriteria T1.
#   sh host/run_variants.sh      (dari folder edge-dev-app; butuh results/edge_replay dari export_sessions.py)
# Varian acuan memakai host/rtrack_ref.c; varian "device" memakai rtrack.c (fixed-point, sama dengan firmware).
set -e
cd "$(dirname "$0")/.."
D=~/Skripsi/radar-h10-study/results/edge_replay
B=host/build
mkdir -p $B
cc -O2 -DRT_USE_DOUBLE=0 -DRT_EXACT_PATH=1 -o $B/replay_f host/replay.c host/rtrack_ref.c -lm
cc -O2 -o $B/replay_dev host/replay.c rtrack.c -lm
# nama : biner fe_every resp fast
VARIAN="A_float_persis:replay_f:1:0:0 C_tanpa_napas_cepat:replay_f:1:1:1 D_device_fe6:replay_f:6:1:1 dev:replay_dev:1:1:1"
for v in $VARIAN; do
  nm=${v%%:*}; r=${v#*:}; bin=${r%%:*}; r=${r#*:}; fe=${r%%:*}; r=${r#*:}; rs=${r%%:*}; fa=${r#*:}
  for p in P01 P02 P03 P04 P05 P06 P07 P08 P09 P10; do echo "$p"; done | \
    xargs -P 4 -I{} sh -c "$B/$bin $D/{}.bin $B/{}_$nm.csv $fe $rs $fa 2>/dev/null"
  (cd ~/Skripsi/radar-h10-study && .venv/bin/python -W ignore "$OLDPWD/host/validate.py" --csv-dir "$OLDPWD/$B" \
      --suffix "_$nm" --json "$OLDPWD/$B/val_$nm.json" | tail -1)
done
