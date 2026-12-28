# 変更の履歴

[English](CHANGELOG.md)

Mod を使う人に関わる変更を、版ごとに載せます。機能の詳しい説明は、[説明のページ](https://gjzkcal.github.io/reforger-skirmisher-ai/ja/)にあります。形式は [Keep a Changelog](https://keepachangelog.com/ja/1.1.0/)、版の番号は [Semantic Versioning](https://semver.org/lang/ja/) に合わせています。

いちばん左の数字が上がるのは、サーバーの設定の書き直しが要るかもしれないときだけです。1.0.0 になるまでは、代わりに真ん中の数字が上がります。

## [Unreleased]

## [0.1.0] - 2026-12-28

Arma Reforger 1.9.0.42 で確かめています。

### Added (追加)

- **車両:** 武装のない車両の乗組員は、敵に気づいても、車両か乗っている兵士が撃たれるまで降りません。煙が出ただけでも降りず、火がつきそうになると降ります。武装のある車両が動けなくなると、敵が近い間、ふつうは銃手が銃座に残ります。
- **声:** 敵に居場所を知られたと思われるまで、分隊が声を出しません。
- **移動:** 敵がいそうだと感じた分隊が、道路を避け、左右に分かれた縦の隊形で、武器を構えて歩きます。敵が近そうなら、隠れられる場所から場所へ移るので、着くまでの時間が延びます。1人で動いていて障害物に突き当たった兵士を、できる場合は回り込ませます。
- **交戦:** まだ気づかれていない分隊が、物陰に移ってから、そろって撃ちます。待つのは長くて15秒です。見えない相手に味方を倒されると、隠れて探します。
- **設定:** この4つを、シナリオか、サーバーの `config.json` で、1つずつ切れます。

[プレイヤーの分隊](https://gjzkcal.github.io/reforger-skirmisher-ai/ja/features/#プレイヤーの分隊)では、一部の働き方が違います。たとえば、声はゲーム本体のままです。

[Unreleased]: https://github.com/gjzkcal/reforger-skirmisher-ai/compare/v0.1.0...main
[0.1.0]: https://github.com/gjzkcal/reforger-skirmisher-ai/releases/tag/v0.1.0
