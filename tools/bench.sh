#!/usr/bin/env bash
# サーバーの負荷を測る。多数の AI を出した同じ状況を、「ゲーム本体だけ (vanilla)」「Mod を入れて機能はすべて無効 (off)」
# 「Mod を入れて機能はすべて有効 (on)」の専用サーバー3台で同時に動かして、比べる。読み方と結果は docs/development.md の「サーバーの負荷」
# 使い方: bash tools/bench.sh [状況: FIGHT、NEAR、MARCH、SNIPE。既定は FIGHT] [巡の数。既定は1。1巡は約3分]
# 環境変数:
#   SKM_SERVER_DIR 専用サーバー (Arma Reforger Server) のフォルダ
#   SKMB_MAXFPS    FPS の上限 (既定は 60)
#   SKMB_VARIANTS  流す通り (既定は "vanilla off on")。1つにすると、ほかのサーバーに邪魔されない値になる
set -u
SCENARIO="${1:-FIGHT}"
ROUNDS="${2:-1}"
[[ "$SCENARIO" =~ ^(FIGHT|NEAR|MARCH|SNIPE)$ ]] || { echo "状況は FIGHT、NEAR、MARCH、SNIPE のどれか: $SCENARIO"; exit 1; }
[[ "$ROUNDS" =~ ^[1-9][0-9]*$ ]] || { echo "巡の数は、1 以上の整数で指定する: $ROUNDS"; exit 1; }
[ -n "${SKM_SERVER_DIR:-}" ] || { echo "SKM_SERVER_DIR に、専用サーバーのフォルダを設定する"; exit 1; }
EXE="$SKM_SERVER_DIR/ArmaReforgerServerDiag.exe"
[ -f "$EXE" ] || { echo "実行ファイルが見つからない: $EXE"; exit 1; }
MAXFPS="${SKMB_MAXFPS:-60}"
[[ "$MAXFPS" =~ ^[1-9][0-9]*$ ]] || { echo "FPS の上限は、1 以上の整数で指定する: $MAXFPS"; exit 1; }
read -r -a VARIANTS <<< "${SKMB_VARIANTS:-vanilla off on}"
[ "${#VARIANTS[@]}" -gt 0 ] || { echo "SKMB_VARIANTS が空"; exit 1; }
for variant in "${VARIANTS[@]}"; do
  [[ "$variant" =~ ^(vanilla|off|on)$ ]] || { echo "通りは vanilla、off、on のどれか: $variant"; exit 1; }
done

REPO="$(cd "$(dirname "$0")/.." && pwd)"
REPO_WIN="$(cygpath -w "$REPO")"
MOD_ID="6B2E8D41A7C35F90"
HEADER_OFF="{6B2E8D41A7C35FD1}Configs/SKMB/Header_AllOff.conf"

# サーバーのスレッドごとの、使った CPU 時間。1行目は「時刻 全体」、2行目からは「スレッド 時間」(ミリ秒)。
# FPS の上限に届いている間は、フレームの長さに差が出ないので、余裕の減り方は、これで見る。
# プロセスが見つからなければ、何も書かない。0 と書くと、usage が、もっともらしい割合を出してしまう
snapshot() {
  powershell -NoProfile -Command "try { \$p = Get-Process -Id $1 -ErrorAction Stop } catch { exit 1 }; \"\$([DateTimeOffset]::Now.ToUnixTimeMilliseconds()) \$([int64]\$p.TotalProcessorTime.TotalMilliseconds)\"; foreach (\$t in \$p.Threads) { try { \"\$(\$t.Id) \$([int64]\$t.TotalProcessorTime.TotalMilliseconds)\" } catch {} }" | tr -d '\r'
}

# 2回の記録の差から、いちばん使ったスレッド (ゲームの処理の本体) と、全体の割合を出す
usage() {
  awk 'FNR == 1 { if (NR == 1) { t0 = $1; p0 = $2 } else { t = $1 - t0; p = $2 - p0 } next }
    NR == FNR { before[$1] = $2; next }
    ($1 in before) { d = $2 - before[$1]; if (d > top) top = d }
    END { if (t > 0 && top > 0) printf "main=%.1f%%,all=%.0f%%", top * 100 / t, p * 100 / t; else printf "main=?,all=?" }' "$1" "$2"
}

run_one() {
  local slot=$1 variant=$2 profile="$REPO/tests/profile/bench$1" args=() winpid="" log="" newest before i code=1
  mkdir -p "$profile"
  rm -f "$profile"/cpu[123]
  before=$(ls -t "$profile/logs" 2> /dev/null | head -1)
  [ "$variant" = vanilla ] || args+=(-addons "$MOD_ID")
  [ "$variant" = off ] && args+=(-MissionHeader "$HEADER_OFF")
  cd "$SKM_SERVER_DIR" || return 1
  # 起動してから PID を控えるまでに止められると、止める相手が分からない。その間は、止められたことだけを控える
  local stopped="" pid=""
  trap 'stopped=1' INT TERM HUP
  "$EXE" -gproj "$REPO_WIN\\bench\\addon.gproj" -addonsDir "$(cygpath -w "$SKM_SERVER_DIR/addons"),$REPO_WIN" -profile "$(cygpath -w "$profile")" -server "worlds/GameMaster/GM_Arland.ent" -addr "127.0.0.1:$((2190 + slot))" -maxFPS "$MAXFPS" "-skmbScenario=$SCENARIO" "${args[@]}" > /dev/null 2>&1 &
  pid=$!
  # 止めるのは、ここで起動したプロセスだけにする (tools/test.sh と同じ)
  stop() {
    local id
    id=$(cat "/proc/$pid/winpid" 2> /dev/null)
    if [ -n "$id" ]; then
      taskkill //F //PID "$id" > /dev/null 2>&1 && wait "$pid" 2> /dev/null
    else
      kill "$pid" 2> /dev/null
    fi
  }
  trap 'stop; exit 130' INT TERM HUP
  [ -n "$stopped" ] && { stop; exit 130; }

  for ((i = 0; i < 400; i++)); do
    sleep 1
    [ -n "$winpid" ] || winpid=$(cat "/proc/$pid/winpid" 2> /dev/null)
    newest=$(ls -t "$profile/logs" 2> /dev/null | head -1)
    [ -n "$newest" ] && [ "$newest" != "$before" ] && log="$profile/logs/$newest/console.log"
    if [ -n "$log" ] && [ -f "$log" ]; then
      [ -f "$profile/cpu1" ] || { grep -q "SKMB,PHASE_BEGIN,1" "$log" && snapshot "$winpid" > "$profile/cpu1"; }
      [ -f "$profile/cpu2" ] || { grep -q "SKMB,PHASE_BEGIN,2" "$log" && snapshot "$winpid" > "$profile/cpu2"; }
      grep -q "SKMB,END" "$log" && { snapshot "$winpid" > "$profile/cpu3"; code=0; break; }
      grep -q "Can't compile" "$log" && break
      # 診断版は、例外の後、プロセスを残したまま、先へ進まない
      grep -qi "virtual machine exception" "$log" && break
    fi
    kill -0 "$pid" 2> /dev/null || break
  done
  stop

  # 途中の処理が抜けると、その分だけ軽く見える
  if [ -n "$log" ] && grep -qi "virtual machine exception" "$log"; then
    echo "$variant: 実行時のエラーがある。元のログ: $log"
    return 1
  fi
  # 引数を間違えると、Mod のないまま動いて、差がないように見えてしまう
  local loaded=0 wanted=1
  [ "$variant" = vanilla ] && wanted=0
  [ -n "$log" ] && grep -q "under name SkirmisherAI$" "$log" && loaded=1
  if [ "$code" -ne 0 ] || [ "$loaded" -ne "$wanted" ] || [ "$(grep -c "SKMB,RESULT" "$log")" -ne 2 ]; then
    echo "$variant: 測れなかった (Mod の読み込み: $loaded)。元のログ: $log"
    [ -n "$log" ] && grep -m5 "SKMB,FAIL\|Can't compile\|Unable to start replication\|SCRIPT    (E)" "$log"
    return 1
  fi
  # ヘッダーを読めないと、有効のままの値を、無効の値として記録してしまう
  # 項目を並べて比べると、後から足した項目が有効のままでも、気づけない
  local settings
  settings=$(grep "SKM,SETTINGS,source=header," "$log" | tail -1)
  if [ "$variant" = off ] && { [ -z "$settings" ] || [[ "$settings" == *=1* ]]; }; then
    echo "off: 機能を無効にする設定が、読まれていない。元のログ: $log"
    return 1
  fi

  local used
  for i in 1 2; do
    used=$(usage "$profile/cpu$i" "$profile/cpu$((i + 1))")
    [[ "$used" == *"?"* ]] && { echo "$variant: CPU の使用時間を読めなかった"; return 1; }
    echo "$variant,$used,$(grep "SKMB,RESULT,.*phase=$i," "$log" | sed 's/^.*SKMB,RESULT,//' | tr -d '\r')"
  done
  # 重い処理が、測っている間に起きたかを見る数
  [ "$loaded" -eq 0 ] || echo "$variant,work,search=$(grep -c "SKM,HIDING,SEARCH" "$log"),bound=$(grep -c "SKM,BOUND,MOVE" "$log"),prepare=$(grep -c "SKM,ENGAGE,PREPARE" "$log"),cover=$(grep -c "SKM,ENGAGE,TAKE_COVER" "$log"),longestSearchMs=$(grep "SKM,HIDING,SEARCH" "$log" | sed -n 's/^.*,ms=\([0-9]*\).*$/\1/p' | sort -n | tail -1)"
}

# 自動テストの parallel と同時に流すと、互いに CPU を取り合い、値が比べられない
mkdir -p "$REPO/tests/profile" "$REPO/tests/data"
LOCK="$REPO/tests/profile/parallel.lock"
if ! mkdir "$LOCK" 2> /dev/null; then
  echo "ほかの測定か、parallel か、config-check が動いている (PID $(cat "$LOCK/pid" 2> /dev/null))。強制終了などで残ったものなら、ArmaReforgerServerDiag が動いていないことを確かめてから、$LOCK を消す"
  exit 1
fi
echo $$ > "$LOCK/pid"
trap 'kill $(jobs -pr) 2> /dev/null; wait; rm -rf "$LOCK"' EXIT
trap 'trap "" INT TERM HUP; exit 130' INT TERM HUP

RECORD="$REPO/tests/data/$(date +%Y-%m-%d_%H%M%S)-bench-$SCENARIO.log"
STATUS=0
for ((round = 0; round < ROUNDS; round++)); do
  CHILDREN=()
  for i in "${!VARIANTS[@]}"; do
    # 番号ごとの癖 (起動の順など) が、いつも同じ通りに乗らないように、巡ごとに組み合わせをずらす
    run_one "$i" "${VARIANTS[$(((i + round) % ${#VARIANTS[@]}))]}" > "$REPO/tests/profile/bench$i.out" 2>&1 &
    CHILDREN+=($!)
  done
  for child in "${CHILDREN[@]}"; do
    wait "$child" || STATUS=1
  done
  for i in "${!VARIANTS[@]}"; do
    sed "s/^/$((round + 1)),/" "$REPO/tests/profile/bench$i.out"
  done | tee -a "$RECORD"
  [ "${PIPESTATUS[1]}" -eq 0 ] || { echo "記録を書けなかった: $RECORD"; STATUS=1; }
done
echo "記録: $RECORD"
exit "$STATUS"
