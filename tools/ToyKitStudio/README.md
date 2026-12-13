# ToyKit Studio でキャラクターを作る

ランチャーの左のメニューで、**ツール** の **ToyKit Studio** を選び、**Character** タブでモデルを選択する。モデルを切り替えると未保存の編集はリセットされる。

1. **ID** にキャラクターの種類を入力する。既存の忍者とは別に作る場合は、例えば `NinjaScout` にする。ゲーム内に表示する名前は **Name** に入力する。
2. **Collider** タブの **Body** と **Attack** で判定の位置と大きさを、**Sensor** タブで視野角と索敵距離を調整する。パネル上部のチェックボックスで範囲を確認できる。黄色は視野角の外でも検知する距離を表す。
3. **Save JSON** で任意の作業フォルダを選び、保存先を確認して **Save** または **Overwrite** を押す。ファイル名は `NinjaScout.json` のようにIDで決まる。上書き時は直前のファイルを `.json.bak01`、`.json.bak02` の順に残す。
4. 採用する JSON をソース側の `Game/OniTaiji/Assets/Characters/` 直下に手動でコピーする。
5. 新しい ID は使うシーンの `DefineWorld()` で、`LoadLayout` より前に `RegisterCharacterFile("Characters/NinjaScout.json");` を追加する。既存ファイルの差し替えだけなら登録の変更は不要。CMake では [環境構築](../../doc/setup/README.md) と同じ手順で `PrepareRun` を実行する。
6. OnitaijiのFieldまたはSnowFieldに入る。既存IDならシーン内の同じ種類の個体に反映される。新しいIDならF10のScene Viewerで敵のスポーンポイントまたはNPCを追加し、配置を保存する。

**Load JSON** で任意の場所の JSON を選んで再編集できる。開くと編集中の内容が置き換わる。保存対象はモデル、名前、判定、索敵、戦闘または逃走の設定。カメラ、ガイド、プレビュー用の再生状態は含まない。**JSON** タブで保存前のJSONを確認し、コピーできる。

## 操作パネルとプレビュー

`Application_Settings.json` の `debug.enabled` と `debug.editorWindow` が両方とも `true` なら、操作パネルはF9・F10と同じ別ウィンドウに開く。閉じたときはプレビューの **Controls** ボタンで再表示できる。どちらかが無効な場合やウィンドウを作成できない場合は、プレビューの右側に表示する。

- **Animation** でクリップの再生と速度を調整する。**Behavior** で敵の戦闘条件やNPCの逃走設定を編集する。
- プレビューをドラッグすると回転し、ホイールでズームする。**Camera** で高さの調整と視点のリセットができる。
- **Grid** は1単位ごとの地面の目盛り、**Axes** は原点からの正方向を赤（X）、緑（Y）、青（Z）で示す。**Top view** では索敵範囲全体を真上から確認できる。

## モーションをアクションに割り当てる

**Animation** タブの **Browse clips** で、割り当てを変更せずにモデルのクリップを試せる。**Action assignments** の各行で番号と名前を見ながらクリップを選ぶと、割り当てと同時にプレビューを開始する。

| アクション | ゲーム内での用途 |
|---|---|
| Idle | 出現時・待機中・攻撃終了後 |
| Wander / Return | 徘徊・出現地点への帰還 |
| Alert / Flee / Observe | 逃走型の警戒・逃走・様子見 |
| Chase / Attack | 戦闘中の追跡・攻撃 |
| Retreat / Combat watch / Strafe | 戦闘中の離脱・様子見・横移動 |
| Hit reaction / Death | 被弾・死亡 |

- 非戦闘NPCには **Idle** と **Flee** の2行が表示される。敵は行動パターンで使用するアクションだけをゲーム内で再生する。
- **Once** は攻撃・被弾・死亡を1回再生し、プレビューでは最終姿勢を保持する。**Loop** はそれ以外の動きを繰り返す。プレビューの再生速度は保存されない。
- **Reset assignments** でモーションだけをモデルの標準値に戻せる。**Save JSON** で確定し、Onitaijiでシーンを開き直すと反映される。

## Behavior で行動を組み合わせる

**Routine** で平常時の行動を選ぶ。**Idle** は待機、**Wander** は出現位置の周囲を徘徊、**Flee** は発見すると逃走・観察する。敵の Flee は平常時に徘徊する。非戦闘NPCは Idle と Flee のみ選べる。

敵は **Start combat** を組み合わせる。**None** でも敵として被弾するが、攻撃判定は作らない。**OnSight** は視界での発見を逃走より優先し、**OnDamage** は被弾をきっかけに反撃する。

| 作りたい行動 | Routine | Start combat |
|---|---|---|
| 見張り、発見したら追う | Idle | OnSight |
| 徘徊し、攻撃されるまで手を出さない | Wander | OnDamage |
| 普段は逃げ、被弾すると反撃する | Flee | OnDamage |
| 逃げるだけの敵 | Flee | None |

- **Flee and observe** で逃走速度、見失う距離、停止距離、再逃走距離、逃走・観察時間の幅を設定する。再逃走させる場合は Stop range、Resume distance、Lose distance の順に大きくする。
- **Combat** で追跡速度、攻撃開始距離、クールダウン、戦闘終了距離、離脱や横移動の速度・時間・確率を調整する。確率と低HPの境界は0〜1で、0.25は25%を表す。Attack range は攻撃を始める距離で、実際に届く範囲は Collider で調整する。
- **Reset behavior** でモデルの行動設定を初期値に戻す。HP、ダメージ、モーションは維持する。行動の切り替えで隠れた数値も保存される。

## Test AI で動作を確認する

操作パネル上部の **Test AI** で、編集中の値をそのまま使って平地に1体を生成する。保存は不要。ピンクの十字がプレイヤー役のターゲット。開始時の位置は原点の前方8で、座標はX・Zともに−48〜48の範囲で変更できる。

1. **Top view** で地面をクリックまたはドラッグしてターゲットを動かす。ホイールでズームする。座標スライダーと **Close / In front / Behind / Far** でも動かせる。Top viewを外すとキャラクターを追うカメラになり、ドラッグで回転する。
2. **Live behavior** で現在の行動、センサーの検知、距離を確認する。**Sensor** の黄色い範囲内では、背後から近づいても検知される。
3. 敵の **Damage enemy** は指定した量のダメージを直接与える。OnDamage の反撃、低HPでの行動、死亡を試せる。**Hits** は敵がターゲットにダメージを与えた回数。
4. **Attack** をオンにすると、攻撃開始距離を円、実際の攻撃範囲を箱で表示する。判定が有効な間は箱が明るくなる。攻撃を始めても届かない場合は、Behavior の Attack range と Collider の Attack を見比べる。
5. **Restart** でターゲットの指定位置を維持したまま両者を再生成する。**Stop test** で編集に戻る。テスト用の位置、HPやヒット数はJSONには保存されない。

## 保存とゲームへの反映

作業フォルダに保存しただけではゲームに反映されない。シーンの開始時に、ゲームは `RegisterCharacterFile` で指定した JSON だけを Assets から読み込む。Ninja、Bunny、Noriko は生成関数が生成のたびに読み込み、失敗した場合はモデルの初期値を使う。以下の登録スキップと再スポーンの扱いは `RegisterCharacterFile` の場合。ファイル名と JSON 内の `id` は大文字小文字まで揃える。読み込みに失敗した定義はログに残し、登録をスキップする。再スポーンにはシーン開始時の定義を使うため、更新後はシーンを開き直す。

以前のユーザー設定フォルダは自動で読み書きしない。旧版で保存した JSON を使う場合は、必要なファイルだけを手動でコピーする。

## ゲームとの関係と、他のゲームで使う

Studio とゲームが共有するのは [キャラクターJSON](../../doc/reference/toykit/05-kit-character.md) の形式だけで、互いのコードは参照しない。Studio は起動時に `Game/*/Assets/studio.json` を探して、編集するゲームの情報を読む（[Onitaijiの例](../../Game/OniTaiji/Assets/studio.json)）。別のゲームはこのファイルを置けば追加でき、複数ある場合は **Open project** で選ぶ。書式は [KitCharacter](../../doc/reference/toykit/05-kit-character.md) を参照する。

## Onitaijiの対応モデル

敵には `Monsters/Big/*.gltf` の共通アニメーション構成、非戦闘NPCには `Field/noriko.glb` を使用する。Bunnyの輪郭はモデルに応じて適用する。敵のモデルの初期値には名前や戦闘特性などキャラクターごとの値を含めない。作成済みのキャラクターを編集する場合は **Load JSON** で `Characters/*.json` を開く。Dino・Orcはゲームでは `MakeDino`・`MakeOrc` の値を使う。JSONのバージョンは `4`。表示設定（フォント、ロックオン画像、名前の高さ、輪郭など）は `appearance` に保存する。行動は `routine`、`flee`、敵専用の `wanderRadius` と `combat` で表し、モデル内のクリップ番号は `motions` に保存する。バージョン1・2の敵は従来の反撃設定と徘徊半径から行動を復元する。バージョン `1` の敵は従来の標準値、NPCは `flee.idleClip` と `flee.fleeClip` を引き継ぎ、次の保存時に新形式へ移行する。バージョン3以前のファイルはゲームでは読み込めないため、Studioで開いて保存し直す。各シーンの地形、個体の座標、再出現の設定は従来どおりシーンのJSONで管理する。
