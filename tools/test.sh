#!/usr/bin/env bash
# Mod とテストをコンパイルだけする (compile。Workbench)、ゲーム本体の診断版で自動テストを流す (run)、
# または専用サーバーの診断版で自動テストを流す (server)。
# 使い方: bash tools/test.sh compile
#         bash tools/test.sh run [組: ケース名、組の名前 (BASIC、STAGE、VOICE、VEHICLE、GUNNER)、ALL を + でつないだもの。既定は BASIC。STAGE、VEHICLE、GUNNER、ALL は 10分では終わらないので、上限の分を付ける。目安は docs/development.md] [上限の分]
#         bash tools/test.sh server [組] [上限の分]   専用サーバーの診断版で流す (SKM_SERVER_DIR が要る)
# 環境変数:
#   SKM_GAME_DIR   ゲーム本体のフォルダ (既定は Steam の標準の場所)
#   SKM_TOOLS_DIR  Arma Reforger Tools のフォルダ (compile だけで使う)
#   SKM_SERVER_DIR 専用サーバー (Arma Reforger Server) のフォルダ (server だけで使う)
#   SKMT_HEADER    -MissionHeader に渡すミッションヘッダー (設定の読み込みのテスト用)
#   SKMT_EXPECT    結果に含まれているはずの文字列。なければ失敗にする
#   SKMT_CONTACT   車両のケースと、敵のいる銃手のケースで、敵を出す距離 (m)。なければ、テストが持つ既定の距離
#   SKMT_SITE      テストで物を出す場所 (x,z)。なければ、カメラの位置か、テストが持つ既定の場所
# 注意: compile と run は、Steam にログインした状態で動く。同じ Steam のアカウントで別の Arma を動かしていると、
#       起動できない。server は、ログに Steam へのログインの記録が出ない (2026-11-30 に確かめた)。
# NOTE: server では、サーバーの設定ファイル (-config) を使わない。-config は、手元の Mod と一緒に使えないため
#       (「-config cannot be used together with addons!」で止まる。2026-11-30)。ワールドを -server で直接開く。
set -u
MODE="${1:-compile}"
SUITE="${2:-BASIC}"
LIMIT_MIN="${3:-10}"

REPO="$(cd "$(dirname "$0")/.." && pwd)"
REPO_WIN="$(cygpath -w "$REPO")"
GAMEDIR="${SKM_GAME_DIR:-/c/Program Files (x86)/Steam/steamapps/common/Arma Reforger}"
TOOLSDIR="${SKM_TOOLS_DIR:-/c/Program Files (x86)/Steam/steamapps/common/Arma Reforger Tools}"
# Mod の本体 (addon/) は、テストのプロジェクトが依存する先として、リポジトリの直下から探させる
ADDONS="$(cygpath -w "$GAMEDIR/addons"),$REPO_WIN"
GPROJ="$REPO_WIN\\tests\\addon.gproj"
DOCS="$USERPROFILE/OneDrive/Documents/My Games"
[ -d "$DOCS" ] || DOCS="$USERPROFILE/Documents/My Games"

if [ "$MODE" = "compile" ]; then
  EXE="$TOOLSDIR/Workbench/ArmaReforgerWorkbenchSteamDiag.exe"
  LOGROOT="$DOCS/ArmaReforgerWorkbench/logs"
elif [ "$MODE" = "server" ]; then
  [ -n "${SKM_SERVER_DIR:-}" ] || { echo "SKM_SERVER_DIR に、専用サーバーのフォルダを設定する"; exit 1; }
  EXE="$SKM_SERVER_DIR/ArmaReforgerServerDiag.exe"
  ADDONS="$(cygpath -w "$SKM_SERVER_DIR/addons"),$REPO_WIN"
  # ログを、リポジトリの中の専用のフォルダに出させる。ほかの起動のログと混ざらない
  PROFILE="$REPO/tests/profile"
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
if [ "$MODE" = "compile" ]; then
  "$EXE" -addonsDir "$ADDONS" -gproj "$GPROJ" -wbModule=ScriptEditor -exitAfterInit > /dev/null 2>&1 &
elif [ "$MODE" = "server" ]; then
  # -maxFPS: 公式の手引きが、専用サーバーでは上限を付けるよう勧めている (上限なしの場合と、比べてはいない)
  "$EXE" -gproj "$GPROJ" -addonsDir "$ADDONS" -profile "$(cygpath -w "$PROFILE")" -server "worlds/GameMaster/GM_Arland.ent" -maxFPS 60 -skmtAutoExit "-skmtSuite=$SUITE" "${HEADER[@]}" > /dev/null 2>&1 &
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
    taskkill //F //PID "$winpid" > /dev/null 2>&1
  else
    kill "$PID" 2> /dev/null
  fi
}
# 途中でやめた (Ctrl+C など) ときに、起動したプロセスを残さない。残ると、次の起動とぶつかる
trap 'stop; exit 130' INT TERM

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

for ((i = 0; i < LIMIT_MIN * 6; i++)); do
  grep -q "SKMT,END" "$LOG" && break
  kill -0 "$PID" 2> /dev/null || break
  sleep 10
done
sleep 5
stop

mkdir -p "$REPO/tests/data"
OUT="$REPO/tests/data/$(date +%Y-%m-%d_%H%M%S)-$SUITE.log"
grep "SKM,\|SKMT,\|SCRIPT    (E)\|VIRTUAL MACHINE EXCEPTION\|Virtual Machine Exception\|Wrong GUID" "$LOG" > "$OUT"
grep "SKM,\|SKMT," "$OUT" | sed 's/^.*\(SKMT\?,\)/\1/'
grep -q "SKMT,END" "$OUT" || { echo "END まで進まなかった"; exit 1; }
grep -qi "virtual machine exception" "$OUT" && { echo "実行時のエラーがある"; exit 1; }
grep -q "SKMT,FAIL" "$OUT" && { echo "失敗したケースがある"; exit 1; }
# 合格だが、見たかった経路を通らなかったケース。失敗にはしない (本体の動きが、回によって変わるため)。流し直す目安に、最後に出す
grep -q "SKMT,UNTESTED" "$OUT" && echo "確かめられなかったケースがある (SKMT,UNTESTED の行)"
if [ -n "${SKMT_EXPECT:-}" ]; then
  grep -qF "$SKMT_EXPECT" "$OUT" || { echo "期待した行がない: $SKMT_EXPECT"; exit 1; }
  echo "期待どおり: $SKMT_EXPECT"
fi
exit 0
