#!/usr/bin/env bash
# Mod とテストをコンパイルだけする (compile。Workbench)、ゲーム本体の診断版で自動テストを流す (run)、
# または専用サーバーの診断版で自動テストを流す (server。複数台を同時に起動するのが parallel)。
# 使い方: bash tools/test.sh compile
#         bash tools/test.sh run [組: ケース名、組の名前 (BASIC、STAGE、VOICE、VEHICLE、GUNNER、ROAD、HIDE、BOUND、ENGAGE、DETOUR、OWNBUSH、RELOAD、AIM、WEAKSPOT、AMMO、CROWD)、ALL を + でつないだもの。既定は BASIC。BASIC、DETOUR、RELOAD、AIM、WEAKSPOT、AMMO、CROWD のほかの組と ALL は 10分では終わらないか、ぎりぎりなので、上限の分を付ける。目安は docs/development.md] [上限の分]
#         bash tools/test.sh server [組] [上限の分]   専用サーバーの診断版で流す (SKM_SERVER_DIR が要る)
#         bash tools/test.sh parallel [組を , で区切ったもの] [上限の分]   組ごとに専用サーバーを1台ずつ同時に起動して流す。
#             既定は、ALL を6つに分けた GUNNER,VEHICLE+VOICE,BASIC+STAGE+BOUND+DETOUR,ROAD+HIDE+RELOAD+AIM+WEAKSPOT+AMMO+CROWD,ENGAGE,OWNBUSH と、55分。55分は、この分け方に合わせた値なので、
#             ALL のように長い組を渡すときは、上限の分を付ける
# 環境変数:
#   SKM_GAME_DIR   ゲーム本体のフォルダ (既定は Steam の標準の場所)
#   SKM_TOOLS_DIR  Arma Reforger Tools のフォルダ (compile だけで使う)
#   SKM_SERVER_DIR 専用サーバー (Arma Reforger Server) のフォルダ (server と parallel で使う)
#   SKMT_HEADER    -MissionHeader に渡すミッションヘッダー (設定の読み込みのテスト用)
#   SKMT_EXPECT    結果に含まれているはずの文字列。なければ失敗にする
#   SKMT_CONTACT   車両のケースと、敵のいる銃手のケースで、敵を出す距離 (m)。なければ、テストが持つ既定の距離
#   SKMT_SITE      テストで物を出す場所 (x,z)。なければ、カメラの位置か、テストが持つ既定の場所
#   SKMT_INSTANCE  parallel が、起動するサーバーの番号を渡す。プロファイルのフォルダとポートを、番号ごとに分ける
# 注意: compile と run は、Steam にログインした状態で動く。同じ Steam のアカウントで別の Arma を動かしていると、
#       起動できない。server は、ログに Steam へのログインの記録が出ない (2026-11-30 に確かめた)。
# NOTE: server では、サーバーの設定ファイル (-config) を使わない。-config は、手元の Mod と一緒に使えないため
#       (「-config cannot be used together with addons!」で止まる。2026-11-30)。ワールドを -server で直接開く。
set -u
MODE="${1:-compile}"
SUITE="${2:-BASIC}"
LIMIT_MIN="${3:-10}"
# 数でない上限は、ゲームを起動した後の計算で、止める処理を通らずに終わらせ、起動したプロセスを残す
[[ "$LIMIT_MIN" =~ ^[1-9][0-9]*$ ]] || { echo "上限の分は、1 以上の整数で指定する: $LIMIT_MIN"; exit 1; }
[ $# -le 3 ] || { echo "引数が多い。parallel の組は , で、組の中のケースは + でつなぐ: $*"; exit 1; }

REPO="$(cd "$(dirname "$0")/.." && pwd)"
REPO_WIN="$(cygpath -w "$REPO")"
GAMEDIR="${SKM_GAME_DIR:-/c/Program Files (x86)/Steam/steamapps/common/Arma Reforger}"
TOOLSDIR="${SKM_TOOLS_DIR:-/c/Program Files (x86)/Steam/steamapps/common/Arma Reforger Tools}"
# Mod の本体 (addon/) は、テストのプロジェクトが依存する先として、リポジトリの直下から探させる
ADDONS="$(cygpath -w "$GAMEDIR/addons"),$REPO_WIN"
GPROJ="$REPO_WIN\\tests\\addon.gproj"
DOCS="$USERPROFILE/OneDrive/Documents/My Games"
[ -d "$DOCS" ] || DOCS="$USERPROFILE/Documents/My Games"

if [ "$MODE" = "parallel" ]; then
  [ -n "${SKM_SERVER_DIR:-}" ] || { echo "SKM_SERVER_DIR に、専用サーバーのフォルダを設定する"; exit 1; }
  # 既定の分け方は、組の時間がなるべくそろうもの。2026-12-22 に3台で流して、GUNNER が約33分、VEHICLE+VOICE が約31分、
  # BASIC+STAGE が約18分で、1台ずつ流したときの時間とほぼ同じだった。ROAD は約13分、HIDE は約15分 (2026-12-23)、BOUND は約16分、
  # ENGAGE は約31分 (2026-12-26)。DETOUR は約6分 (2026-12-27)、OWNBUSH は約41分 (2026-12-29)、RELOAD は約6分、AIM は約1分 (2026-12-30)、WEAKSPOT は約5分、AMMO は約1分 (2026-12-31)、CROWD は約3分 (2027-01-01)。
  # BASIC から AMMO までを1台で流すと49分かかったので (2026-12-31)、短い ROAD+HIDE に移した。ENGAGE と OWNBUSH は、どの組に足しても55分を超えるので、分ける
  SPEC="${2:-GUNNER,VEHICLE+VOICE,BASIC+STAGE+BOUND+DETOUR,ROAD+HIDE+RELOAD+AIM+WEAKSPOT+AMMO+CROWD,ENGAGE,OWNBUSH}"
  LIMIT_MIN="${3:-55}"
  IFS=',' read -r -a PARTS <<< "$SPEC"
  for part in "${PARTS[@]}"; do
    # 空の組は、子の既定 (BASIC) に化けて、指定していない組が流れる
    [ -n "$part" ] || { echo "空の組がある: $SPEC"; exit 1; }
  done
  if [ -z "${2:-}" ]; then
    # 組を足したときに、既定の分け方に足し忘れると、その組を流さないまま成功になる
    CASES="$REPO/tests/scripts/Game/SKMT/SKMT_Cases.c"
    ALL_GROUPS=$(grep -o 'group == "[^"]*"' "$CASES" | cut -d'"' -f2)
    # 定数で比べる組は、上の形に合わない。数を比べないと、その組だけが黙って抜ける
    [ -n "$ALL_GROUPS" ] && [ "$(grep -c 'group == ' "$CASES")" -eq "$(wc -w <<< "$ALL_GROUPS")" ] || { echo "SKMT_Cases.c から、組の一覧を読めない"; exit 1; }
    for group in $ALL_GROUPS; do
      [[ "+${SPEC//,/+}+" == *"+$group+"* ]] || { echo "既定の分け方に、$group の組が入っていない: $SPEC"; exit 1; }
    done
  fi
  # 番号ごとのポートとフォルダは、どの parallel でも同じなので、重ねて流すと、後のものは起動できず、先のもののまとめも壊れる
  mkdir -p "$REPO/tests/profile"
  LOCK="$REPO/tests/profile/parallel.lock"
  # 残ったロックを、自動では引き継がない。親だけが強制終了されると、サーバーが動いたまま残りうるのに、親の PID では分からないため
  if ! mkdir "$LOCK" 2> /dev/null; then
    echo "ほかの parallel か、負荷の測定 (bench.sh) か、config-check.sh が動いている (PID $(cat "$LOCK/pid" 2> /dev/null))。強制終了などで残ったものなら、test.sh と bench.sh と config-check.sh と ArmaReforgerServerDiag が動いていないことを確かめてから、$LOCK を消す"
    exit 1
  fi
  echo $$ > "$LOCK/pid"
  # 子の test.sh は、止められると、自分が起動したサーバーだけを止めてから終わる。起動の途中で止めても残さないよう、起動の前に置く。
  # CHILDREN に足す前の子も止めるため、jobs で選ぶ。EXIT に置くのは、出力の相手が先に閉じて終わるときも、子より先にロックを消さないため
  trap 'kill $(jobs -pr) 2> /dev/null; wait; rm -rf "$LOCK"' EXIT
  # 子を待つ間に、もう一度止められると、待たずにロックを消してしまうので、2回目からは受けない
  trap 'trap "" INT TERM HUP; exit 130' INT TERM HUP
  CHILDREN=()
  for i in "${!PARTS[@]}"; do
    mkdir -p "$REPO/tests/profile/p$i"
    SKMT_INSTANCE=$i bash "$0" server "${PARTS[$i]}" "$LIMIT_MIN" > "$REPO/tests/profile/p$i/test.out" 2>&1 &
    CHILDREN+=($!)
    echo "起動: $i ${PARTS[$i]} ($(date +%T))"
  done

  STATUS=0
  CODES=()
  for i in "${!PARTS[@]}"; do
    wait "${CHILDREN[$i]}"
    CODES+=($?)
    [ "${CODES[$i]}" -eq 0 ] || STATUS=1
  done
  echo "終了: $(date +%T)"
  # 組ごとの行は多いので、ここでは件数と、見るべき行だけを出す。すべての行は、組ごとの記録 (tests/data) にある。
  # 子の出力 (test.out) は次の実行で上書きされるので、まとめも tests/data に残す
  mkdir -p "$REPO/tests/data"
  SUMMARY="$REPO/tests/data/$(date +%Y-%m-%d_%H%M%S)-parallel.log"
  for i in "${!PARTS[@]}"; do
    OUTFILE="$REPO/tests/profile/p$i/test.out"
    RECORD=$(sed -n 's/^記録: //p' "$OUTFILE")
    ERRORS="-"
    # 本体がゲームを閉じるときに出す行は、数えない。サーバーを止める時機しだいで、記録に入ったり入らなかったりする
    [ -f "$RECORD" ] && ERRORS=$(grep "SCRIPT    (E)" "$RECORD" | grep -vc "SCR_BaseResupplySupportStationComponent' needs a entity catalog manager")
    echo "== $i ${PARTS[$i]}: 終了コード ${CODES[$i]}、終わったケース $(grep -c "^SKMT,FINISH" "$OUTFILE")、スクリプトのエラー $ERRORS 行"
    grep "^SKMT,\(FAIL\|UNTESTED\)" "$OUTFILE"
    grep -v "^SKMT\?," "$OUTFILE"
  done | tee "$SUMMARY"
  if [ "${PIPESTATUS[1]}" -eq 0 ]; then
    echo "まとめ: $SUMMARY"
  else
    echo "まとめを書けない: $SUMMARY"
    STATUS=1
  fi
  exit "$STATUS"
fi

if [ "$MODE" = "compile" ]; then
  EXE="$TOOLSDIR/Workbench/ArmaReforgerWorkbenchSteamDiag.exe"
  LOGROOT="$DOCS/ArmaReforgerWorkbench/logs"
elif [ "$MODE" = "server" ]; then
  [ -n "${SKM_SERVER_DIR:-}" ] || { echo "SKM_SERVER_DIR に、専用サーバーのフォルダを設定する"; exit 1; }
  EXE="$SKM_SERVER_DIR/ArmaReforgerServerDiag.exe"
  ADDONS="$(cygpath -w "$SKM_SERVER_DIR/addons"),$REPO_WIN"
  # ログを、リポジトリの中の専用のフォルダに出させる。ほかの起動のログと混ざらない
  PROFILE="$REPO/tests/profile"
  ADDR=()
  if [ -n "${SKMT_INSTANCE:-}" ]; then
    PROFILE="$PROFILE/p$SKMT_INSTANCE"
    # NOTE: 同時に起動したサーバーは、同じポート (既定は 2001) を取り合い、後のものが「Unable to start replication」で止まる。
    #       -server で開くときは -bindPort が効かず、-addr で分けられた (実行ファイルの中の文字列から見つけた。2026-12-22)。
    #       1台のときの既定のポートとは重ねないので、parallel の最中にも、1台の server を流せる
    ADDR=(-addr "127.0.0.1:$((2101 + SKMT_INSTANCE))")
  fi
  mkdir -p "$PROFILE"
  LOGROOT="$PROFILE/logs"
else
  EXE="$GAMEDIR/ArmaReforgerSteamDiag.exe"
  LOGROOT="$DOCS/ArmaReforger/logs"
fi
[ -f "$EXE" ] || { echo "実行ファイルが見つからない: $EXE"; exit 1; }

BEFORE=$(ls -t "$LOGROOT" 2> /dev/null | head -1)
cd "$(dirname "$EXE")" || exit 1
HEADER=()
[ -n "${SKMT_HEADER:-}" ] && HEADER=(-MissionHeader "$SKMT_HEADER")
[ -n "${SKMT_SITE:-}" ] && HEADER+=("-skmtSite=$SKMT_SITE")
[ -n "${SKMT_CONTACT:-}" ] && HEADER+=("-skmtContact=$SKMT_CONTACT")
# 起動してから PID を控えるまでに止められると、止める相手が分からない。その間は、止められたことだけを控える
STOPPED=""
trap 'STOPPED=1' INT TERM HUP
if [ "$MODE" = "compile" ]; then
  "$EXE" -addonsDir "$ADDONS" -gproj "$GPROJ" -wbModule=ScriptEditor -exitAfterInit > /dev/null 2>&1 &
elif [ "$MODE" = "server" ]; then
  # -maxFPS: 公式の手引きが、専用サーバーでは上限を付けるよう勧めている (上限なしの場合と、比べてはいない)
  "$EXE" -gproj "$GPROJ" -addonsDir "$ADDONS" -profile "$(cygpath -w "$PROFILE")" -server "worlds/GameMaster/GM_Arland.ent" -maxFPS 60 -skmtAutoExit "-skmtSuite=$SUITE" "${ADDR[@]}" "${HEADER[@]}" > /dev/null 2>&1 &
else
  # -forceUpdate: 1.9 から、ウィンドウが裏にあると処理が止まるため
  "$EXE" -gproj "$GPROJ" -addonsDir "$ADDONS" -world "worlds/GameMaster/GM_Arland.ent" -window -noSound -forceUpdate -skmtAutoExit "-skmtSuite=$SUITE" "${HEADER[@]}" > /dev/null 2>&1 &
fi
PID=$!

# 止めるのは、ここで起動したプロセスだけにする。名前 (taskkill /IM) で止めると、
# 同じ名前で別に開いている Workbench やゲームまで落とし、保存していない編集を失わせる
stop() {
  local winpid
  winpid=$(cat "/proc/$PID/winpid" 2> /dev/null)
  if [ -n "$winpid" ]; then
    # 終わるまで待つ。待たないと、ポートとフォルダが空く前に、次の起動ができてしまう
    taskkill //F //PID "$winpid" > /dev/null 2>&1 && wait "$PID" 2> /dev/null
  else
    kill "$PID" 2> /dev/null
  fi
}
# 途中でやめた (Ctrl+C など) ときに、起動したプロセスを残さない。残ると、次の起動とぶつかる
trap 'stop; exit 130' INT TERM HUP
[ -n "$STOPPED" ] && { stop; exit 130; }

# 新しいログができて、ゲームのスクリプトが読まれる (またはコンパイルに失敗する) まで待つ
LOG=""
for ((i = 0; i < 120; i++)); do
  sleep 2
  NEWEST=$(ls -t "$LOGROOT" 2> /dev/null | head -1)
  [ -n "$NEWEST" ] && [ "$NEWEST" != "$BEFORE" ] && LOG="$LOGROOT/$NEWEST/console.log"
  [ -n "$LOG" ] && grep -q "Module: Game;\|Can't compile" "$LOG" 2> /dev/null && break
done
if [ -z "$LOG" ]; then
  echo "新しいログが見つからない"
  stop
  exit 1
fi

fail() {
  echo "$1"
  grep -n -A3 "SCRIPT    (E)" "$LOG" | head -40
  stop
  exit 1
}

grep -q "Can't compile" "$LOG" && fail "コンパイル失敗:"
# プロジェクトが読めていないと、本体だけがコンパイルされて、成功に見えてしまう
grep -q "SkirmisherAITests" "$LOG" || fail "テストのプロジェクトが読み込まれていない:"
grep -q "under name SkirmisherAI$" "$LOG" || fail "Mod の本体が読み込まれていない:"

if [ "$MODE" = "compile" ]; then
  # -exitAfterInit で自分から終わるが、固まったときに待ち続けないよう、上限を付ける
  for ((i = 0; i < 90; i++)); do
    kill -0 "$PID" 2> /dev/null || break
    sleep 2
  done
  if kill -0 "$PID" 2> /dev/null; then
    echo "Workbench が終了しない"
    stop
    exit 1
  fi
  # コンパイルが通ったときの終了コードは 0 (2026-11-30 に確かめた)
  wait "$PID" || { echo "Workbench が異常終了した"; exit 1; }
  echo "コンパイル成功"
  exit 0
fi

REASON="上限の $LIMIT_MIN 分に達した"
for ((i = 0; i < LIMIT_MIN * 6; i++)); do
  grep -q "SKMT,END" "$LOG" && break
  # 診断版は、例外の後、プロセスを残したまま、先へ進まない
  grep -qi "virtual machine exception" "$LOG" && { REASON="実行時の例外で止まった: $(grep -m1 "^Reason:" "$LOG" | tr -d '\r')"; break; }
  kill -0 "$PID" 2> /dev/null || { REASON="途中で終了した"; break; }
  sleep 10
done
# 落ちるときは、END の約4秒後に落ちた (2026-12-25)。早く止めると、落ちたことに気付けない
sleep 12
stop

mkdir -p "$REPO/tests/data"
# 同時に起動したサーバーは、同じ組を同じ秒に終えうるので、番号を付けて分ける。
# 組の名前を切るのは、ケースを多くつなぐと、ファイル名の長さの上限 (255文字) を超えて、記録を書けないため
OUT="$REPO/tests/data/$(date +%Y-%m-%d_%H%M%S)-${SUITE:0:120}${SKMT_INSTANCE:+-p$SKMT_INSTANCE}.log"
grep "SKM,\|SKMT,\|SCRIPT    (E)\|VIRTUAL MACHINE EXCEPTION\|Virtual Machine Exception\|Wrong GUID" "$LOG" > "$OUT"
[ -f "$OUT" ] || { echo "記録を書けない。元のログ: $LOG"; exit 1; }
echo "記録: $OUT"
grep "SKM,\|SKMT," "$OUT" | sed 's/^.*\(SKMT\?,\)/\1/'
if ! grep -q "SKMT,END" "$OUT"; then
  echo "END まで進まなかった ($REASON)。元のログ: $LOG"
  # ポートがほかのプロセスに使われている
  grep "Unable to start replication" "$LOG"
  exit 1
fi
grep -qi "virtual machine exception" "$OUT" && { echo "実行時のエラーがある"; exit 1; }
# ケースがすべて終わってから落ちることもある。メモリの壊れは、ゲームを閉じるときに見つかることが多い (2026-12-25)
grep -q "Application crashed" "$LOG" && { echo "ゲームが落ちた。元のログ: $LOG"; exit 1; }
grep -q "SKMT,FAIL" "$OUT" && { echo "失敗したケースがある"; exit 1; }
# 合格だが、見たかった経路を通らなかったケース。失敗にはしない (本体の動きが、回によって変わるため)。流し直す目安に、最後に出す
grep -q "SKMT,UNTESTED" "$OUT" && echo "確かめられなかったケースがある (SKMT,UNTESTED の行)"
if [ -n "${SKMT_EXPECT:-}" ]; then
  grep -qF "$SKMT_EXPECT" "$OUT" || { echo "期待した行がない: $SKMT_EXPECT"; exit 1; }
  echo "期待どおり: $SKMT_EXPECT"
fi
exit 0
