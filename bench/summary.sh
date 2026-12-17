#!/bin/bash
# Builds summary.md from the raw wrk output of one run.
# Rows are metrics, columns are tests (file / mode / server).
OUT=${1:?usage: bench/summary.sh bench/results/<run>}

# Column order: small page first, keep-alive before close, webserv before nginx.
files=()
for path in index.html big.bin; do
  for mode in keepalive close; do
    for srv in webserv nginx; do
      f="$OUT/wrk-$mode-$srv-$path.txt"
      [ -f "$f" ] && files+=("$f")
    done
  done
done
[ ${#files[@]} -eq 0 ] && { echo "no wrk-*.txt files in $OUT"; exit 1; }

# Prints one table row: metric name, then one value per file.
# $2 is an awk program that prints the value from one wrk file.
row() {
  local line="| $1 |"
  for f in "${files[@]}"; do
    line+=" $(awk "$2" "$f") |"
  done
  echo "$line"
}

{
  # header: "index.html<br>keepalive webserv" etc.
  header="| |"; sep="|---|"
  for f in "${files[@]}"; do
    name=$(basename "$f" .txt)          # wrk-keepalive-webserv-index.html
    name=${name#wrk-}                   # keepalive-webserv-index.html
    mode=${name%%-*}; rest=${name#*-}   # keepalive | webserv-index.html
    srv=${rest%%-*};  file=${rest#*-}   # webserv   | index.html
    header+=" $file<br>$mode $srv |"; sep+="---|"
  done
  echo "$header"; echo "$sep"

  row "Requests/sec"  '/^Requests\/sec/ {print $2}'
  row "Transfer/sec"  '/^Transfer\/sec/ {print $2}'
  row "p50 latency"   '$1=="50%" {print $2}'
  row "p99 latency"   '$1=="99%" {print $2}'
  # only the non-zero error counters, or "0" if the line is missing
  row "Socket errors" '/Socket errors/ {gsub(",",""); for (i=3;i<=NF;i+=2) if ($(i+1)!=0) s=s $i" "$(i+1)" "}
                       END {sub(/ $/,"",s); print (s ? s : "0")}'
} > "$OUT/summary.md"
cat "$OUT/summary.md"
