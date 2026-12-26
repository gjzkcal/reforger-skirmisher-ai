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
# 起動の前に作業フォルダを移すので、相対パスのままでは見つからなくなる
SKM_SERVER_DIR="$(cd "$SKM_SERVER_DIR" && pwd)" || exit 1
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
ALL_OFF="{6B2E8D41A7C35FE1}Missions/SKMC_AllOff.conf"

# 負荷の測定 (bench.sh) と同時に流すと、CPU を取り合い、測った値がゆがむので、ロックを共有する
mkdir -p "$WORK" || exit 1
LOCK="$REPO/tests/profile/parallel.lock"
if ! mkdir "$LOCK" 2> /dev/null; then
  echo "ほかの config-check か、parallel か、負荷の測定 (bench.sh) が動いている (PID $(cat "$LOCK/pid" 2> /dev/null))。強制終了などで残ったものなら、ArmaReforgerServerDiag が動いていないことを確かめてから、$LOCK を消す"
  exit 1
fi
echo $$ > "$LOCK/pid"
trap 'kill $(jobs -pr) 2> /dev/null; wait; rm -rf "$LOCK"' EXIT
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
	protected bool m_bSKMC_Started;

	override protected void OnMissionSet(MissionHeader mission)
	{
		super.OnMissionSet(mission);
		SCR_MissionHeader header = SCR_MissionHeader.Cast(mission);
		if (!header || m_bSKMC_Started)
			return;

		m_bSKMC_Started = true;

		// 再起動や、シナリオの切り替えの後など、設定ファイルの上書きが載っていないヘッダーが、後から渡される場合を起こす
		string values = SKMC_Values();
		values += SKMC_ApplyLater(header.GetHeaderResourceName());
		values += SKMC_ApplyLater("$ALL_ON");
		values += SKMC_ApplyLater(header.GetHeaderResourceName());
		values += SKMC_ApplyLater("$ALL_OFF");
		Print(string.Format("SKMC,players=%1", header.m_iPlayerCount) + values);
	}

	protected string SKMC_ApplyLater(ResourceName path)
	{
		// 読めなかったヘッダーは、取り込まれないだけで、値は合ってしまうことがある
		SCR_MissionHeader header = SCR_MissionHeader.Cast(MissionHeader.ReadMissionHeader(path));
		if (!header)
			return ",unread";

		// SKM_Settings に直接渡すと、Mod が OnMissionSet で取り込まなくなっても、気づけない
		OnMissionSet(header);
		return SKMC_Values();
	}

	protected string SKMC_Values()
	{
		SKM_Settings settings = SKM_Settings.Get();
		return string.Format(",%1%2%3%4", settings.m_bVehicle, settings.m_bVoice, settings.m_bMovement, settings.m_bEngagement);
	}
}
EOF
# シナリオが無効にした項目が読まれることと、それを設定ファイルで有効に戻せることを見る。本体には、そういうシナリオがない
scenario() {
  local name=$1 settings=$2 file="$WORK/addons/rally/${1#*\}}"
  mkdir -p "$(dirname "$file")"
  cat > "$file" << EOF
SCR_MissionHeader : "$ARLAND" {
$settings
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
scenario "$VOICE_OFF" " m_bSKM_Voice 0"
scenario "$ALL_OFF" " m_bSKM_Vehicle 0
 m_bSKM_Voice 0
 m_bSKM_Movement 0
 m_bSKM_Engagement 0"

# 名前、シナリオ、missionHeader の中身、期待する値。1つだけ書く場合を、項目ごとに見る (SKM_Settings のどこかに足し忘れると、合わなくなる)。
# 値は、車両、声、移動、交戦の順。設定ファイルのヘッダーの後と、続けて渡す4つ (同じシナリオ、すべて有効のシナリオ、同じシナリオ、
# すべて無効のシナリオ) の後の、合わせて5つ。m_iPlayerCount は本体の項目で、設定ファイルが読まれたことの目印にする
CASES=(
  "nothing|$ARLAND|\"m_iPlayerCount\": 91|1111,1111,1111,1111,0000"
  "vehicle-false|$ARLAND|\"m_iPlayerCount\": 92, \"m_bSKM_Vehicle\": false|0111,0111,0111,0111,0000"
  "voice-0|$ARLAND|\"m_iPlayerCount\": 93, \"m_bSKM_Voice\": 0|1011,1011,1011,1011,0000"
  "movement-0|$ARLAND|\"m_iPlayerCount\": 94, \"m_bSKM_Movement\": 0|1101,1101,1101,1101,0000"
  "engagement-0-conflict|$CONFLICT|\"m_iPlayerCount\": 95, \"m_bSKM_Engagement\": 0|1110,1110,1110,1110,0000"
  "scenario-off|$VOICE_OFF|\"m_iPlayerCount\": 96|1011,1011,1111,1011,0000"
  "scenario-off-back-on|$VOICE_OFF|\"m_iPlayerCount\": 97, \"m_bSKM_Voice\": 1|1111,1111,1111,1111,0100"
)

run_case() {
  local slot=$1 name=$2 scenario=$3 header=$4 expected=$5 dir="$WORK/$2" port=$((2230 + $1)) players pid="" stopped="" id log line i want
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
    grep -qs "SKMC,\|Can't compile" "$dir"/logs/*/console.log && break
    kill -0 "$pid" 2> /dev/null || break
  done
  stop

  log=$(ls "$dir"/logs/*/console.log 2> /dev/null | head -1)
  line=$(grep -hs "SKMC," "$log" | head -1 | sed 's/^.*SKMC,/SKMC,/' | tr -d '\r')
  players=$(sed -n 's/.*"m_iPlayerCount": \([0-9]*\).*/\1/p' "$dir/config.json")
  want="SKMC,players=$players,$expected"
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
