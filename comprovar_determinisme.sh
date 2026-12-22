#!/bin/bash
# Comprova que la versió concurrent és determinista: per a cada fitxer de ciutats,
# la millor solució i la matriu final de feromones (bit a bit, format %a) han de ser
# idèntiques per a qualsevol nombre de fils, i també entre execucions repetides.
# Ús: ./comprovar_determinisme.sh [hormigas] [iteraciones]
H=${1:-200}
I=${2:-300}
FILS="1 2 3 4 5 7 8 16"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

make -s AntTspDebug || exit 1
errors=0
for f in Ciudades/tsp10.txt Ciudades/tsp20.txt Ciudades/tsp40.txt Ciudades/tsp50.txt; do
    for t in $FILS; do
        for rep in 1 2; do
            ./AntTspDebug -c "$f" -h "$H" -i "$I" -t "$t" > "$TMP/out" 2> "$TMP/fer_${t}_${rep}"
            grep "Mejor solución" "$TMP/out" > "$TMP/sol_${t}_${rep}"
        done
    done
    ok=1
    for t in $FILS; do
        for rep in 1 2; do
            cmp -s "$TMP/sol_1_1" "$TMP/sol_${t}_${rep}" || { ok=0; echo "  DIFERENT solució: $f -t $t (rep $rep)"; }
            cmp -s "$TMP/fer_1_1" "$TMP/fer_${t}_${rep}" || { ok=0; echo "  DIFERENT feromones: $f -t $t (rep $rep)"; }
        done
    done
    if [ $ok -eq 1 ]; then
        echo "OK  $f (-h $H -i $I, fils: $FILS) -> $(grep -o 'longitud [0-9.]*' "$TMP/sol_1_1")"
    else
        errors=1
    fi
done
exit $errors
