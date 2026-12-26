#!/usr/bin/env bash
# サーバーの設定ファイル (config.json) の missionHeader に書いた設定が、この Mod に届くかを確かめる。約15秒
# 使い方: SKM_SERVER_DIR='<専用サーバーのフォルダ>' bash tools/config-check.sh
# NOTE: -config での起動は、始めの読み込み直しで、手元の Mod を外す。外されないのは、公式の追加データ (addons/rally) だけなので、
#       Mod のコピーを、その名前と GUID で、先に見つかる場所に置く (2026-12-26、1.9.0.42)。
#       -noBackend なので、外のサービスにはつながない。サーバーは、ワールドを読み込んだ後、自分で終わる。
#       設定は、その前に読まれるので、読んだ値は見られる。Workshop から入れた Mod での確認の代わりにはならない。
#       起動パラメータ -MissionHeader で渡すヘッダーは、見ていない (tools/test.sh の SKMT_HEADER と SKMT_EXPECT で見る)
set -u
[ -n "${SKM_SERVER_DIR:-}" ] || { echo "SKM_SERVER_DIR に、専用サーバーのフォルダを設定する"; exit 1; }
EXE="$SKM_SERVER_DIR/ArmaReforgerServerDiag.exe"
[ -f "$EXE" ] || { echo "実行ファイルが見つからない: $EXE"; exit 1; }
REPO="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$REPO/tests/profile/config-check"
RALLY_GUID="6566A2D70498DA6B"
LIMIT_S=90
ARLAND="{2BBBE828037C6F4B}Missions/22_GM_Arland.conf"
CONFLICT="{C41618FD18E9D714}Missions/23_Campaign_Arland.conf"
ALL_ON="{ECC61978EDCC2B5A}Missions/23_Campaign.conf"
VOICE_OFF="{6B2E8D41A7C35FE0}Missions/SKMC_VoiceOff.conf"
MOVEMENT_OFF="{6B2E8D41A7C35FE1}Missions/SKMC_MovementOff.conf"

if ! mkdir -p "$WORK" || ! mkdir "$WORK/lock" 2> /dev/null; then
  echo "ほかの config-check が動いている。強制終了で残ったものなら、ArmaReforgerServerDiag が動いていないことを確かめてから、$WORK/lock を消す"
  exit 1
fi
trap 'kill $(jobs -pr) 2> /dev/null; wait; rmdir "$WORK/lock"' EXIT
# 後始末の間に、もう一度止められると、ロックが残るので、2回目からは受けない
trap 'trap "" INT TERM HUP; exit 130' INT TERM HUP

# 前のコピーが残ると、cp がその中に入れ子で写し、古いコードを確かめてしまう
rm -rf "$WORK/addons" || exit 1
mkdir -p "$WORK/addons" && cp -r "$REPO/addon" "$WORK/addons/rally" || exit 1
rm -f "$WORK/addons/rally/resourceDatabase.rdb" "$WORK/addons/rally/addon.gproj"
cat > "$WORK/addons/rally/RallyDLC.gproj" << EOF
GameProject {
 ID "RallyDLC"
 GUID "$RALLY_GUID"
 TITLE "RallyDLC"
 Dependencies {
  "58D0FB3206B6F859"
 }
}
EOF
# ゲームの開始まで進まないので、Mod の START の行は出ない。ヘッダーが届いた時点の値を、ここで出す
cat > "$WORK/addons/rally/scripts/Game/SKM/SKMC_ConfigProbe.c" << EOF
modded class ArmaReforgerScripted
{
	override protected void OnMissionSet(MissionHeader mission)
	{
		super.OnMissionSet(mission);
		SCR_MissionHeader header = SCR_MissionHeader.Cast(mission);
		if (!header)
			return;

		// 再起動や、シナリオの切り替えの後など、設定ファイルの上書きが載っていないヘッダーが、後から渡される場合を起こす
		string later = SKMC_ApplyLater(header.GetHeaderResourceName());
		later += SKMC_ApplyLater("$ALL_ON");
		later += SKMC_ApplyLater(header.GetHeaderResourceName());
		string kept = SKM_Settings.Get().ToLogString();
		later += SKMC_ApplyLater("$MOVEMENT_OFF");
		Print(string.Format("SKMC,players=%1,later=%2,", header.m_iPlayerCount, later) + kept + ",other," + SKM_Settings.Get().ToLogString());
	}

	// 読めなかったヘッダーは、取り込まれないだけで、値は合ってしまう。読めたことと、中身を、結果に出す
	protected string SKMC_ApplyLater(ResourceName path)
	{
		SCR_MissionHeader header = SCR_MissionHeader.Cast(MissionHeader.ReadMissionHeader(path));
		if (!header)
			return "-";

		SKM_Settings.TryApplyHeader(header);
		if (header.SKM_IsAnyDisabled())
			return "1";

		return "0";
	}
}
EOF
# 機能を無効にしているシナリオを作る
scenario() {
  local name=$1 setting=$2 file="$WORK/addons/rally/${1#*\}}"
  mkdir -p "$(dirname "$file")"
  cat > "$file" << EOF
SCR_MissionHeader : "$ARLAND" {
 $setting 0
}
EOF
  cat > "$file.meta" << EOF
MetaFileClass {
 Name "$name"
 Configurations {
  CONFResourceClass PC {
  }
  CONFResourceClass HEADLESS : PC {
  }
 }
}
EOF
}
scenario "$VOICE_OFF" m_bSKM_Voice
scenario "$MOVEMENT_OFF" m_bSKM_Movement

# 名前、シナリオ、missionHeader の中身、期待する値。1つだけ無効にする場合を、項目ごとに見る (SKM_IsAnyDisabled に足し忘れると、読まれない)。
# m_iPlayerCount は本体の項目で、設定ファイルが読まれたことの目印にする
CASES=(
  "nothing|$ARLAND|\"m_iPlayerCount\": 91|vehicle=1,voice=1,movement=1,engagement=1"
  "vehicle-false|$ARLAND|\"m_iPlayerCount\": 92, \"m_bSKM_Vehicle\": false|vehicle=0,voice=1,movement=1,engagement=1"
  "voice-0|$ARLAND|\"m_iPlayerCount\": 93, \"m_bSKM_Voice\": 0|vehicle=1,voice=0,movement=1,engagement=1"
  "movement-0|$ARLAND|\"m_iPlayerCount\": 94, \"m_bSKM_Movement\": 0|vehicle=1,voice=1,movement=0,engagement=1"
  "engagement-0-conflict|$CONFLICT|\"m_iPlayerCount\": 95, \"m_bSKM_Engagement\": 0|vehicle=1,voice=1,movement=1,engagement=0"
  "scenario-off|$VOICE_OFF|\"m_iPlayerCount\": 96|vehicle=1,voice=0,movement=1,engagement=1"
  "scenario-off-back-on|$VOICE_OFF|\"m_iPlayerCount\": 97, \"m_bSKM_Voice\": 1|vehicle=1,voice=1,movement=1,engagement=1"
)

run_case() {
  local slot=$1 name=$2 scenario=$3 header=$4 expected=$5 dir="$WORK/$2" port=$((2230 + $1)) players pid="" stopped="" id log line i other=$5 later=0001 want
  # 何も無効にしていなければ、後から来た別のシナリオの設定を取り込む
  [[ "$expected" == *=0* ]] || other="vehicle=1,voice=1,movement=0,engagement=1"
  # 後から渡すヘッダー4つ (同じシナリオ、別のシナリオ、同じシナリオ、移動を無効にしたシナリオ) が、何かを無効にしているか
  [ "$scenario" = "$VOICE_OFF" ] && later=1011
  # 前のログが残ると、前の結果を読んでしまう
  if ! rm -rf "$dir" || ! mkdir -p "$dir/run"; then
    echo "FAIL $name: 作業フォルダを用意できない: $dir"
    return 1
  fi
  cat > "$dir/config.json" << EOF
{
  "bindAddress": "127.0.0.1", "bindPort": $port, "publicAddress": "127.0.0.1", "publicPort": $port,
  "game": {
    "name": "config check", "password": "local", "passwordAdmin": "localadmin",
    "scenarioId": "$scenario",
    "maxPlayers": 2, "visible": false, "crossPlatform": false,
    "gameProperties": { "battlEye": false, "missionHeader": { $header } },
    "mods": []
  }
}
EOF
  # サーバーのフォルダで起動すると、本物の addons/rally が、コピーより先に見つかる
  cd "$dir/run" || return 1
  stop() {
    id=$(cat "/proc/$pid/winpid" 2> /dev/null)
    if [ -n "$id" ]; then
      taskkill //F //PID "$id" > /dev/null 2>&1 && wait "$pid" 2> /dev/null
    else
      kill "$pid" 2> /dev/null
    fi
  }
  # 起動してから PID を控えるまでに止められると、止める相手が分からない。その間は、止められたことだけを控える
  trap 'stopped=1' INT TERM HUP
  "$EXE" -config "$(cygpath -w "$dir/config.json")" -noBackend -gproj "$(cygpath -w "$SKM_SERVER_DIR/addons/data/ArmaReforger.gproj")" -addonsDir "$(cygpath -w "$WORK/addons"),$(cygpath -w "$SKM_SERVER_DIR/addons")" -profile "$(cygpath -w "$dir")" -maxFPS 30 > /dev/null 2>&1 &
  pid=$!
  trap 'stop; exit 130' INT TERM HUP
  [ -n "$stopped" ] && { stop; exit 130; }
  for ((i = 0; i < LIMIT_S; i++)); do
    sleep 1
    grep -qs "SKMC,\|Can't compile\|ENGINE *(E)" "$dir"/logs/*/console.log && break
    kill -0 "$pid" 2> /dev/null || break
  done
  stop

  log=$(ls "$dir"/logs/*/console.log 2> /dev/null | head -1)
  line=$(grep -hs "SKMC," "$log" | head -1 | sed 's/^.*SKMC,/SKMC,/' | tr -d '\r')
  players=$(sed -n 's/.*"m_iPlayerCount": \([0-9]*\).*/\1/p' "$dir/config.json")
  want="SKMC,players=$players,later=$later,$expected,other,$other"
  if [ "$line" = "$want" ]; then
    echo "OK   $name: $expected"
    return 0
  fi
  echo "FAIL $name: 期待 $want / 実際 ${line:-(設定の行がない)}。元のログ: ${log:-なし}"
  [ -n "$log" ] && grep -hm3 "Can't compile\|ENGINE *(E)" "$log"
  return 1
}

STATUS=0
CHILDREN=()
for i in "${!CASES[@]}"; do
  IFS='|' read -r name scenario header expected <<< "${CASES[$i]}"
  run_case "$i" "$name" "$scenario" "$header" "$expected" &
  CHILDREN+=($!)
done
for child in "${CHILDREN[@]}"; do
  wait "$child" || STATUS=1
done
exit "$STATUS"
