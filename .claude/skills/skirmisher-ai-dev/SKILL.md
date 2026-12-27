---
name: skirmisher-ai-dev
description: Skirmisher AI (Arma Reforger の AI の Mod) のコードを書く、Enforce Script を書く、ゲーム本体の AI のクラスを書き換える、コンパイルや自動テストを流す、テストの結果のログを読むときに使う。Enforce Script と Workbench の落とし穴、ゲーム本体の AI の仕組みの要点、作業の手順をまとめてある。
---

# Skirmisher AI の開発

Arma Reforger の AI の動きを変える Mod。言語は Enforce Script (拡張子は `.c` だが、C 言語ではない。文法は C# や Java に近い)。

この Skill は、作業で実際につまずいて分かったことを、機能を作るたびに足していく。新しく分かったことは、該当する参照のファイルに書き足す。確かめていないことは、確かめていないと書く。

## 作業の流れ

1. ゲーム本体の該当するクラスを読む (下の「ゲーム本体のソース」)
2. `addon/scripts/Game/SKM/` に書く。本体のクラスの書き換えは `Patches/` に、1クラス1ファイルで置く
3. `tests/scripts/Game/SKMT/` に、その機能のケースを足す (足し方は `references/testing.md`)
4. `bash tools/test.sh compile` で、コンパイルを確かめる
5. `bash tools/test.sh run <ケース>` で、ゲームの診断版を起動して確かめる。起動する前に、ユーザーに声をかける
6. Mod を使う人に関わる変更なら、2つの CHANGELOG に書き足す (`.claude/rules/workflow.md` の「変更の履歴と版」)
7. `node tools/check.mjs` を流す (上書き、GUID、接頭辞など。PR でも流れる)
8. コミットして、別のエージェントにレビューさせる (Skill `skirmisher-ai-review`)
9. 結果を PR の本文に書く

手順の詳細は [docs/development.md](../../../docs/development.md)。

## 参照

| ファイル | 読む場面 |
|---|---|
| [references/enforce-script-pitfalls.md](references/enforce-script-pitfalls.md) | Enforce Script を書く前。設定の項目、リソースの参照、`modded class` |
| [references/vanilla-ai-notes.md](references/vanilla-ai-notes.md) | ゲーム本体の AI のクラスを書き換える前。どのクラスが何をしているか |
| [references/testing.md](references/testing.md) | テストのケースを足す、結果のログを読む、テストが思ったように動かないとき |

## ゲーム本体のソース

ゲーム本体のクラスやメソッドは、推測で書かない。必ず実物を読んで、名前と引数を確かめる。

- Bohemia が公開しているスクリプト: https://github.com/BohemiaInteractive/Arma-Reforger-Script-Diff
- 手元のゲームの `addons/data/*.pak` に、スクリプト、Behavior Tree、prefab、設定が入っている。Workbench のリソースの画面で読める
- エンジンの API の宣言は、`scripts/Game/generated/` の下にある。`proto` や `proto external` の付いたメソッドは、エンジン側の実装で、中身は読めず、書き換えもできない

## 決まりごと

`.claude/rules/` に置いてある。コードを書く前に、従う。
