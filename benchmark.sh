#!/bin/bash
# Mesura el temps de la versió seqüencial original (AntTspSec) i de la concurrent
# (AntTspConc) amb diferents nombres de fils. Escriu un CSV: fitxer,versio,fils,rep,temps,longitud
# Ús: ./benchmark.sh [hormigas] [iteraciones] [repeticions] > resultats.csv
H=${1:-1000}
I=${2:-1000}
R=${3:-3}
FILS="1 2 3 4 6 8 12 16"
make -s -B AntTspSec AntTspConc || exit 1
temps() { grep -o "con [0-9]* ciudades: [0-9.]*" | awk '{print $4}'; }
llarg() { grep -o "longitud [0-9.]*" | tail -1 | awk '{print $2}'; }
echo "fitxer,versio,fils,rep,temps,longitud"
for f in Ciudades/tsp40.txt Ciudades/tsp50.txt; do
    for r in $(seq 1 $R); do
        out=$(./AntTspSec -c $f -h $H -i $I)
        echo "$(basename $f .txt),seq,1,$r,$(echo "$out" | temps),$(echo "$out" | llarg)"
        for t in $FILS; do
            out=$(./AntTspConc -c $f -h $H -i $I -t $t)
            echo "$(basename $f .txt),conc,$t,$r,$(echo "$out" | temps),$(echo "$out" | llarg)"
        done
    done
done
