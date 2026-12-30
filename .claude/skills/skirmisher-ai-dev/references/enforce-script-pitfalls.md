# Enforce Script と Workbench の落とし穴

実際につまずいて、原因を確かめたもの。日付は、確かめた日。

## 設定の項目 (`[Attribute]`) に、初期値を書かない

2026-11-30。

```c
// 悪い例: 設定のファイルに m_bVoice 0 と書いても、1 のままになる
[Attribute(defvalue: "1")]
bool m_bVoice = true;

// 良い例
[Attribute(defvalue: "1")]
bool m_bVoice;
```

設定のファイル (`.conf`) やミッションヘッダーから読んだ値が、フィールドの初期値で上書きされる。

`new` で作ったときは、`[Attribute]` の `defvalue` が入らない。`new` で作る場合の既定値は、作った後に代入する。`[Attribute]` の付かないフィールドなら、初期値を書いてよい (`SKM_Settings` を参照)。

## サーバーの設定ファイルから作られるオブジェクトには、`defvalue` が入らない

2026-12-26 (1.9.0.42)。

ミッションヘッダーに、設定をまとめたオブジェクトを持たせて (`ref MySettings m_Settings;`)、サーバーの設定ファイル (`config.json`) の `missionHeader` に `"m_Settings": { "m_bA": 0 }` と書くと、書かなかった項目が、`defvalue` ではなく、0 になる。既定が有効の項目は、1つ書いただけで、残りがすべて無効になった。

- ミッションヘッダーのファイル (`.conf`) で渡したときは、`defvalue` が入る。`.conf` で試しただけでは、気づけない
- ミッションヘッダーに直接持たせた項目 (`SCR_MissionHeader` に足した `bool` や `int`) は、書かなければ、`defvalue` のまま。この Mod の設定は、この形にしている
- 項目の名前を間違えても、エラーは出ない

## `Math.Max` と `Math.Min` は、float を返す

2026-12-26 (1.9.0.42)。

```c
// 悪い例: limit が int.MAX だと、いつも偽になる
return lines < Math.Max(800, limit);

// 良い例
return lines < 800 || lines < limit;
```

int を渡しても、結果は float になる。`int.MAX` に近い値を int と比べると、いつも偽になった。float を int に戻すときに、あふれているとみている (int どうしの比較に直すと、直った)。小さな値では、問題は出ない。

## リソースは、GUID つきで参照する

2026-11-29。

```c
// 悪い例: 「Wrong GUID/name for resource」で読めない
static const ResourceName COST = "Configs/SKM/Roads.conf";

// 良い例
static const ResourceName COST = "{7B1E4C9A2D5F6031}Configs/SKM/Roads.conf";
```

- GUID は、リソースの隣の `.meta` に書かれている。Workbench でリソースを作ると、自動で付く
- 手で書いたリソースには、`.meta` も手で書く。書式は、既存の `.meta` を写す。GUID は、16桁の16進数で、他と重ならない値にする
- `.meta` がないリソースは、起動時に「resource not registered ... Setting null GUID」という警告が出る

## `modded class` の書き方

```c
modded class SCR_AIGroupUtilityComponent
{
	protected ref SKM_SquadState m_SKM_State;

	override void SomeMethod()
	{
		super.SomeMethod();
		// 足す処理
	}
}
```

- ゲーム本体のクラスを、元のファイルに触れずに書き換える。メンバーやメソッドを足すことも、既存のメソッドを `override` することもできる
- 複数の Mod が同じクラスを書き換えると、鎖のようにつながる。`super` を呼ばないと、他の Mod の書き換えが働かなくなる
- 足すメンバーやメソッドの名前には、`SKM_` を入れる。他の Mod と名前が重なると、コンパイルが通らなくなるため
- `proto` の付いたメソッドは、エンジン側の実装で、書き換えられない
- `const` の値は、書き換えられない。値を変えたいときは、その値を使っているメソッドのほうを `override` する
- `private` のメンバーにも、書き換えた側から触れられる。`SCR_AIThreatSystem` の `private SCR_ChimeraAIAgent m_Agent` を、`modded class` の中から読めた (1.9.0.37、2026-12-02 に、コンパイルして、動かして確かめた)。`private` のメソッドの `override` は、試していない

### static メソッドの書き換えが、同じクラスの中からの呼び出しに、届かなかった

`modded class` の中で、static メソッドを `static override` で書き換えても、元のクラスの中から、クラス名を付けずに呼んでいる所 (`Foo()`) では、書き換えが呼ばれなかった。元の処理が、そのまま動いた。同じ呼び出しを、クラス名を付けた形 (`SKM_Exposure.Foo()`) に変えると、呼ばれた。コンパイルは、どちらも通るので、気づきにくい。

- 実際に起きたこと (1.9.0.37、2026-12-04、専用サーバー): テスト用の Mod で、`SKM_Exposure.GetNearestKnownEnemyM` を書き換えて、分隊の知っている敵を隠したつもりだった。`SKM_Exposure.OnFiring` は、これを、クラス名を付けずに呼んでいたので、書き換えは、一度も呼ばれなかった。テストは、隠していない経路で、通っていた
- 見つけ方: 書き換えた側で、呼ばれた回数を数えて、ログに出した。0 回だった。呼び出しを `SKM_Exposure.GetNearestKnownEnemyM(...)` に変えると、32 回になった
- 確かめたのは、この1か所 (同じクラスの中からの、クラス名を付けない呼び出し) だけ。別のクラスから、クラス名を付けて呼ぶ形では、書き換えが届く (本体の `SCR_AIMessageHandling.SendDismountMessage` を書き換えたときに、届いた)。届かない原因が、クラス名を付けないことなのか、同じクラスの中から呼ぶことなのかは、切り分けていない
- 書き換えられることを当てにする static メソッドは、同じクラスの中からも、クラス名を付けて呼ぶ。書き換えが効いたかは、結果ではなく、呼ばれた回数で確かめる

### 設定から作られるクラスは、書き換えない

prefab や設定のファイルの中に、クラスの名前で書かれていて、ゲームがそこから作るクラス (クラスの上に `[BaseContainerProps()]` が付いている) を、`modded class` で書き換えたら、そのクラスが、設定から作られなくなった。コンパイルは通り、エラーも出なかった。確かめたのは、下の1つのクラスだけ。ほかの、設定から作られるクラスでも同じになる、というのは推測で、確かめるまでは、書き換えを避ける。

- 実際に起きたこと (1.9.0.37、2026-12-02、専用サーバー): 銃声への反応 `SCR_AIDangerReaction_WeaponFired` (兵士の prefab `SCR_ChimeraAIAgentFull.et` に書かれている) を書き換えて、メソッドを1つ `override` した。兵士が持つ反応の一覧から、この反応が消え、AI が、銃声にまったく反応しなくなった。書き換えを外すと、戻った
- 見つけ方: 反応の一覧を引いた結果が、空になっていた (`SCR_AIConfigComponent.PerformDangerReaction` の中の `m_mDangerReactions[...]`)。書き換えた機能のテストだけでなく、書き換えたクラスの、本体の動きが残っているかを、テストで見る
- 代わりに: そのクラスが呼ぶ先の、設定から作られないクラス (コンポーネントや、ふつうのクラス) で拾う。銃声は、`SCR_AIGroupPerception.AddOrUpdateGunshot` で拾った
- 2つ目の例 (1.9.0.37、2026-12-03、専用サーバー): 降車の依頼への反応 `SCR_AIGoalReaction_GetOutVehicle` を書き換えて、`PerformReaction` を `override` した。降車の依頼が、兵士にも、分隊にも、働かなくなった (動けない車両から、誰も降りない。降車のウェイポイントでも、降りない)。同じ名前のメソッドを、2つとも `override` しても、同じだった。書き換えを外すと、戻った。代わりに、依頼を出す側の、静的なメソッド (`SCR_AIMessageHandling.SendDismountMessage`) を書き換えた。静的なメソッドは、`static override` で書き換えられ、`super` も呼べた
- 未確認: 書き換えた側にも `[BaseContainerProps()]` を付ければ、作られるのか。反応 (`SCR_AIDangerReaction_*`、`SCR_AIGoalReaction_*`) の2つでは起きた。行動の設定や、ウェイポイントなど、ほかの、設定から作られるクラスでも、同じことが起きるのか

## 文法で、C# や Java と違うところ

- 三項演算子 (`a ? b : c`) は、ない。`if` で書く
- ループの中で宣言する変数にも、初期値を書く (`float d = 0;`)。初期値のない宣言が、回ごとに 0 に戻るかは、確かめていない。戻らなければ、代入しなかった回に、前の回の値が残る [未確認。2026-12-05]
- `string.Format` の引数は、9個まで。それ以上は、2回に分けてつなぐ
- クラスのメンバーの文字列に、直接 `Replace` を呼んでも、書き換わらない。エラーも出ない。ローカルの変数で書き換えてから、メンバーに入れる (2026-12-29)
- オブジェクトを持つメンバーには、`ref` を付ける。付けないと、参照が残らず、消える
- `new X(...).Method()` は、コンパイルが通らない。いったん変数に入れてから呼ぶ (2026-12-23)
- ローカル変数は、`ref` を付けなくても、オブジェクトを持ち続ける。`x = Make();` の `Make` が動いている間は、`x` の前のオブジェクトが、まだ残っている。先に破棄したいときは、`x = null;` を入れてから呼ぶ。`foreach` の変数も、ループを抜けた後まで、最後のオブジェクトを持つことがある。破棄されたことを見るときは、`foreach` を別のメソッドに分ける (2026-12-23、1.9.0.37、専用サーバーで起きた)
- 配列は `array<T>`、オブジェクトの配列は `array<ref T>`。空の配列は `{}` で作れる
- ベクトルは `vector`。成分は `v[0]`、`v[1]`、`v[2]` (X、高さ、Z)
- 後で呼ぶ処理は、`GetGame().GetCallqueue().CallLater(メソッド, ミリ秒, 繰り返すか)`。テストのケースの中では、ケースが持つ `m_Queue` に積む (`testing.md` の「ケースの足し方」)

## 整数と小数を比べるときは、小数を左に置く

左が整数、右が小数の比較では、右の小数が切り捨てられる。`3 < 3.2` は偽になる (`3 < 3` として比べられる)。左が小数なら、正しく比べられる。計算の値そのものは正しいので、ログに出しても気づけない。比べる前に、左を `float` の変数に入れるか、左右を入れ替える (2026-12-23、1.9.0.37、専用サーバーで確かめた)。

```c
// 悪い例: count が 3 のとき、偽になる
if (count < total * 0.4)

// 良い例
if (total * 0.4 > count)
```

## `ref` のないメンバーに、作ったばかりのオブジェクトを渡すと、消える

`new` で作ったものを、そのまま引数に書いて渡し、受け取った側が `ref` のないメンバーに入れると、呼び出しの後に破棄され、次に使ったときに「NULL pointer to instance」の例外になる。呼び出し側が変数で持っている間は動くので、気づきにくい。後まで使うものは、受け取る側のメンバーに `ref` を付ける (2026-12-23、1.9.0.37、専用サーバーで起きた)。

## 小数の式の中では、`%` を使えない

`float x = (i % 5 - 2) * 40.0;` のように、小数の計算の中に `%` を入れると、`i` が整数でも、コンパイルが「Unknown operator '%'」で止まった (1.9.0.42、2026-12-26)。先に `int column = i % 5;` と求めてから使う。

## 長い `||` の式は、コンパイルが止まる

2026-12-06。

`name == "A" || name == "B" || ...` と、比べる式を `||` で 18個つないだら、コンパイルが「Formula too complex」で止まった (変える前の16個では通っていた。17個は試していない)。名前の配列を作って `Contains` で引く形に直した (今は、ケースの一覧の `tests/scripts/Game/SKMT/SKMT_Cases.c` の `Names`)。

止まるのはコンパイルなので、テストの記録が出ない。`tools/test.sh` の後に、いちばん新しい記録を読むスクリプトは、前の回の記録を読んでしまう。読む前に、記録が新しくできたかを確かめる。

## 変数の名前を `map` にしない、`Vector(...)` の中で `%` を使わない、`Normalize()` の戻り値を使わない

2026-12-30、1.9.0.42。どれも、コンパイルが止まる。

- `map` は型の名前なので、`SKM_ArmorMap map = ...` は通らない
- `vector.Normalize()` の戻り値を `float` に入れると、「Incompatible parameter」になる。長さは `vector.Distance`、向きは `Normalized()` で求める
- `Vector(...)` の引数の中で、`int` の `%` を `float` と混ぜると、「Unknown operator '%'」になる。先に `int` の変数に入れる

## バッチファイル (`.bat`) で、括弧の中にパスを展開しない

2026-11-30。

```bat
rem 悪い例: 「\Steam\steamapps\common\Arma の使い方が誤っています。」で止まる
if not exist "%GAME%\ArmaReforgerSteamDiag.exe" (
  echo   %GAME%
)

rem 良い例
if not exist "%GAME%\ArmaReforgerSteamDiag.exe" goto :notfound
```

ゲームの既定の場所は `C:\Program Files (x86)\...` で、`)` を含む。`( )` で囲んだ処理の中で、このパスを展開すると、そこで囲みが終わったと解釈される。cmd は、実行する前に囲みの中をまとめて読むので、条件が成り立たない場合でも、止まる。

起動用のファイルは、書いた PC で、実際に起動して確かめる。`(x86)` を含むパスで、見つかる場合と、見つからない場合の両方を通す。

## Workbench と、ゲームの起動

- コンパイルの確認は、Workbench を `-wbModule=ScriptEditor -exitAfterInit` で起動する。ログに「Can't compile」がなければ成功
- プロジェクトのパスが間違っていても、ゲーム本体だけがコンパイルされて、成功に見える。ログに、自分のプロジェクトの名前が出ているかを、あわせて見る (`tools/test.sh` が見ている)
- ゲームの診断版 (`ArmaReforgerSteamDiag.exe`) は、`-gproj` でプロジェクトを、`-world` でワールドを直接開ける。`-addonsDir` に、ゲームの `addons` を渡さないと、本体が見つからない
- 1.9 から、ウィンドウが裏にあると、処理が止まる。自動で流すときは、`-forceUpdate` を付ける
- `-world` で直接開くと、ミッションヘッダーがゲームに設定されない。ミッションヘッダーを試すときは、`-MissionHeader` で渡して、スクリプトの側で読む
- 同じ Steam のアカウントで、別の Arma が動いていると、起動できない
