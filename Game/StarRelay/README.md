# Star Relay

Studio のプロジェクトは `StarRelay`、シーンと HUD の ID は `Run`。
ビルド先で `./GameApp --game StarRelay` を実行する。

## Studio での編集

- `Characters/Toby.json` はプレイヤー、`Characters/Master.json` は星の届け先。プレイヤーを替えるには、Character Designer で Player 役の定義を保存し、F10 → Layout → Player → Player character で選び、Save JSON + restart を押す。未指定時は Toby を使う。
- `Scenes/Run/Layout.json` の player で開始地点を指定する。npcs に Master を最低 1 人配置する。
- F10 → Layout → + Marker で **Group** を `Stars` にすると星が増え、必要な回収数も変わる。ID は自由に付けられる。
- トゲを増やすには終点と始点を追加し、始点の **Group** を `Spikes` にして **Route to** で終点を選ぶ。終点の Group は空欄でよい。**Period (s)** は往復にかかる秒数、**Phase (deg)** は開始位相（0 で中点から終点へ、90 で終点から出発）。**Save JSON + restart** で反映する。
- 星とトゲは地面からの高さを自動調整する。XZ 座標はプレイ範囲内（X ±16、Z ±9）に置く。配置変更はシーン再読み込みで反映する。
- `Scenes/Run/Environment.json` で時刻や照明を、`HUDs/Run.json` で表示位置や色、フォントを調整する。Controls の操作説明は F10 → HUD の Fixed text で編集できる。Score、Goal、Pulse の値と Deliver の表示条件はゲーム側で更新する。Header と Footer の子要素は親からの相対位置で指定する。

制限時間、トゲの速度、磁石の効果、固定カメラは GameApp.cpp で設定する。
モデル・地形・効果音・フォントは [ToyKit 標準アセット](../../doc/toykit/standard-assets.md) を参照する。キャラクター設定とシーンは Star Relay 専用。
