#!/bin/sh
# Ankara yol agi + yer adlari (OpenStreetMap katkicilari, ODbL), Overpass API uzerinden.
# Bolge 6 parcaya bolunur; inen parca yeniden istenmez, sunucu doluysa artan surelerle beklenir.
# Kullanim: sh core/data/fetch.sh && node core/data/build_map.js
cd "$(dirname "$0")" || exit 1
mkdir -p raw && cd raw || exit 1
U=https://overpass-api.de/api/interpreter
get() { # dosya sorgu
  wait_s=5
  for i in 1 2 3 4 5 6 7; do
    [ -s "$1" ] && return 0
    code=$(curl -sS -m 120 -A "scooter-route-demo/1.0" -o "$1.tmp" -w "%{http_code}" --data-urlencode "data=$2" "$U")
    if [ "$code" = 200 ] && grep -q '"elements"' "$1.tmp" && ! grep -q '"remark"' "$1.tmp"; then mv "$1.tmp" "$1"; echo "$1 tamam"; return 0; fi
    echo "$1 $code, ${wait_s}s bekleniyor"; sleep $wait_s; wait_s=$((wait_s * 2))
  done
  rm -f "$1.tmp"; echo "$1 ALINAMADI"; return 1
}
H='way[highway~"^(motorway|trunk|primary|secondary|tertiary|unclassified|residential|living_street|service|motorway_link|trunk_link|primary_link|secondary_link|tertiary_link)$"][service!~"parking_aisle|driveway|drive-through"][access!~"^(private|no)$"]'
fail=0; n=1
# once merkez (Gazi Universitesi), sonra cevre
for b in 39.89,32.77,39.96,32.87 39.96,32.77,40.03,32.87 39.82,32.77,39.89,32.87 39.82,32.64,39.925,32.77 39.925,32.64,40.03,32.77 39.82,32.87,40.03,32.95; do
  get "roads_$n.json" "[out:json][timeout:100];$H($b);out body qt;>;out skel qt;" || fail=1
  n=$((n + 1))
done
P='(39.82,32.64,40.03,32.95)'
get places.json "[out:json][timeout:100];(nwr[name][amenity~\"^(university|college|hospital|library|bus_station|theatre|cinema|townhall|school|marketplace)\$\"]$P;nwr[name][railway~\"^(station|halt)\$\"]$P;nwr[name][shop=mall]$P;nwr[name][tourism~\"^(museum|attraction|hotel)\$\"]$P;nwr[name][leisure~\"^(park|stadium)\$\"]$P;node[name][place~\"^(suburb|neighbourhood|quarter|square|town)\$\"]$P;);out center tags qt;" || fail=1
ls -la; exit $fail
