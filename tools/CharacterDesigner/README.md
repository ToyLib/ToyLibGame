# ToyKit Character Designer でキャラクターを作る

ランチャーの左のメニューで、**ツール** の **Character Designer** を選び、**Character** タブでモデルを選択する。モデルを切り替えると未保存の編集はリセットされる。

1. **ID** にキャラクターの種類を入力する。既存の忍者とは別に作る場合は、例えば `NinjaScout` にする。ゲーム内に表示する名前は **Name** に入力する。
2. **Collider** タブの **Body** と **Attack** で判定の位置と大きさを、**Sensor** タブで視野角と索敵距離を調整する。パネル上部のチェックボックスで範囲を確認できる。黄色は視野角の外でも検知する距離を表す。
3. **Save JSON** で任意の作業フォルダを選び、保存先を確認して **Save** または **Overwrite** を押す。ファイル名は `NinjaScout.json` のようにIDで決まる。上書き時は直前のファイルを `.json.bak01`、`.json.bak02` の順に残す。
4. 採用する JSON をソース側の `Game/OniTaiji/Assets/Characters/` 直下に手動でコピーする。
5. 新しい ID は、ゲーム側に JSON を読んで動き方を指定する生成関数を書き（[FieldEnemies.cpp](../../Game/OniTaiji/Actors/FieldEnemies.cpp) の形）、シーンの `DefineWorld()` で `RegisterEnemy` または `RegisterNPC` を追加する。既存ファイルの差し替えだけならコードの変更は不要。CMake では [環境構築](../../doc/setup/README.md) と同じ手順で `PrepareRun` を実行する。
6. OnitaijiのFieldまたはSnowFieldに入る。既存IDならシーン内の同じ種類の個体に反映される。新しいIDならF10のScene Viewerで敵のスポーンポイントまたはNPCを追加し、配置を保存する。

**Load JSON** で任意の場所の JSON を選んで再編集できる。開くと編集中の内容が置き換わる。保存対象はモデル、名前、ネームボード、ロックオン画像、判定、索敵、戦闘または逃走の設定。カメラ、ガイド、プレビュー用の再生状態は含まない。**JSON** タブで保存前のJSONを確認し、コピーできる。

ゲーム側の実装は [JSON から敵・NPC を組み立てて配置する](../../doc/reference/toykit/05-kit-character.md#from-json) で、忍者と Noriko の生成関数を例に説明している。

## OniTaiji のプレイヤーを編集する

**Load JSON** で [Toby.json](../../Game/OniTaiji/Assets/Characters/Toby.json) を開く。モデル一覧から `Hero/hero_f.gltf` を選ぶとプロジェクトの初期値に戻る。ゲームで使うファイル名と ID は `Toby` のままにする。

見た目、ネームボード、本体・攻撃判定、HP、攻撃力、ロックオンの視野角と距離を編集できる。**Test AI** と **Animation** の割り当ては標準 AI 用で、プレイヤー操作のアニメーションはゲーム側で指定する。**Sensor** の黄色い円は Toby の近距離検知範囲を示す。ゲーム内では **F5** で確認できる。詳しくは [OnitaijiPlayer の組み立て](../../doc/examples/onitaiji-player.md) を参照。

## 操作パネルとプレビュー

`Application_Settings.json` の `debug.enabled` と `debug.editorWindow` が両方とも `true` なら、操作パネルはF9・F10と同じ別ウィンドウに開く。閉じたときはプレビューの **Controls** ボタンで再表示できる。どちらかが無効な場合やウィンドウを作成できない場合は、プレビューの右側に表示する。

- **Animation** でクリップの再生と速度を調整する。**Behavior** で標準の行動が使う数値を編集する。
- プレビューをドラッグすると回転し、ホイールでズームする。**Camera** で高さの調整と視点のリセットができる。
- **Grid** は1単位ごとの地面の目盛り、**Axes** は原点からの正方向を赤（X）、緑（Y）、青（Z）で示す。**Top view** では索敵範囲全体を真上から確認できる。

## Sensor で検知範囲を調整する

**FOV** は正面の視野角、**Distance** は最大距離。**Near distance** 以内では背後も検知する。0 にすると全方向検知が無効になり、Distance を超える値を指定しても最大距離の外は検知しない。**Require LOS** をオンにすると、近距離も含めて壁や地面に遮られた相手を検知しない。ガイドには遮蔽物を反映しない。

## Appearance でネームボードとロックオン画像を設定する

- **Name board** で **Font** を選び、名前・文字サイズ・表示の高さ・色を調整する。名前は **Character** タブと共通。戦闘能力がある場合は **Show HP** で名前の横に HP を表示できる。**Font** を **None** にするとネームボードを非表示にできる。
- **Lock-on** で候補の画像を **Candidate**、ロック中の画像を **Locked** に指定する。どちらも **None** で個別に非表示にできる。**Preview** で足元に表示する画像を切り替える。プレビューの選択は保存されない。
- 素材は開いているゲームの `Assets` 以下から選ぶ。フォント（TTF・OTF・TTC）や画像（PNG・JPEG・BMP）を追加したら **Refresh assets** で一覧を更新する。JSON には素材の相対パスを保存する。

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

## Behavior で数値を調整する

Character Designer はキャラクターの見た目と数値を決める。どの行動をするかはゲームのコードで指定するので、JSON には保存しない。

- **Wander radius** で出現位置の周囲を歩く半径を設定する。戦闘能力の有無にかかわらず保存され、徘徊する場合に使われる。
- 戦闘能力がある場合は **HP** と **Damage** も設定できる。
- **Flee and observe** で逃走速度、見失う距離、停止距離、再逃走距離、逃走・観察時間の幅を設定する。再逃走させる場合は Stop range、Resume distance、Lose distance の順に大きくする。
- **Combat** で追跡速度、攻撃開始距離、クールダウン、戦闘終了距離、離脱や横移動の速度・時間・確率を調整する。確率と低HPの境界は0〜1で、0.25は25%を表す。Attack range は攻撃を始める距離で、実際に届く範囲は Collider で調整する。
- **Reset behavior** でモデルの数値を初期値に戻す。HP、ダメージ、モーションは維持する。

## Test AI で動作を確認する

操作パネル上部の **Test AI** で、編集中の値をそのまま使って平地に1体を生成する。保存は不要。ピンクの十字がプレイヤー役のターゲット。開始時の位置は原点の前方8で、座標はX・Zともに−48〜48の範囲で変更できる。

**Test behavior** の **Routine**（待機・徘徊・逃走）と **Start combat**（None・OnSight・OnDamage）で、試す動き方を選ぶ。選び直すと生成し直す。この選択は保存しない。非戦闘NPCは Routine の Idle と Flee だけを選ぶ。

1. **Top view** で地面をクリックまたはドラッグしてターゲットを動かす。ホイールでズームする。座標スライダーと **Close / In front / Behind / Far** でも動かせる。Top viewを外すとキャラクターを追うカメラになり、ドラッグで回転する。
2. **Live behavior** で現在の行動、センサーの検知、距離を確認する。**Sensor** の黄色い範囲内では、背後から近づいても検知される。
3. 敵の **Damage enemy** は指定した量のダメージを直接与える。OnDamage の反撃、低HPでの行動、死亡を試せる。**Hits** は敵がターゲットにダメージを与えた回数。
4. **Attack** をオンにすると、攻撃開始距離を円、実際の攻撃範囲を箱で表示する。判定が有効な間は箱が明るくなる。攻撃を始めても届かない場合は、Behavior の Attack range と Collider の Attack を見比べる（Stop test で編集に戻る）。
5. **Restart** でターゲットの指定位置を維持したまま両者を再生成する。**Stop test** で編集に戻る。テスト用の位置、HPやヒット数はJSONには保存されない。

## 保存とゲームへの反映

作業フォルダに保存しただけではゲームに反映されない。ゲームは Assets 内の JSON を読む。各キャラクターの生成時に読み込み、失敗した場合はログを出して生成を見送る。修正後はシーンを読み直す。ファイル名と JSON 内の `id` は大文字小文字まで揃える。

以前のユーザー設定フォルダは自動で読み書きしない。旧版で保存した JSON を使う場合は、必要なファイルだけを手動でコピーする。

## ゲームとの関係と、他のゲームで使う

Character Designer とゲームが共有するのは [キャラクターJSON](../../doc/reference/toykit/05-kit-character.md) の形式だけで、互いのコードは参照しない。Character Designer は起動時に `Game/*/Assets/studio.json` を探して、編集するゲームの情報を読む（[Onitaijiの例](../../Game/OniTaiji/Assets/studio.json)）。別のゲームはこのファイルを置けば追加でき、複数ある場合は **Open project** で選ぶ。書式は [KitCharacter](../../doc/reference/toykit/05-kit-character.md) を参照する。

## Onitaijiの対応モデル

敵には `Monsters/Big/*.gltf` の共通アニメーション構成、非戦闘NPCには `Field/noriko.glb` を使用する。Bunnyの輪郭はモデルに応じて適用する。敵のモデルの初期値には名前や戦闘特性などキャラクターごとの値を含めない。作成済みのキャラクターを編集する場合は **Load JSON** で `Characters/*.json` を開く。OniTaiji はプレイヤー・敵・NPC を JSON から読み込み、各生成関数のコメントに手動設定例を残している。JSONのバージョンは `5`。表示設定（フォント、ロックオン画像、名前の高さ、輪郭など）は `appearance` に保存する。行動の数値は `flee`、`wanderRadius`、戦闘能力がある場合は `combat` に、モデル内のクリップ番号は `motions` に保存する。バージョン4の `type`、`routine`、`trigger` は読み飛ばすので、そのまま読み込めて、次の保存時に新形式へ移行する。バージョン `1` の敵は従来の標準値、NPCは `flee.idleClip` と `flee.fleeClip` を引き継ぐ。バージョン3以前のファイルはゲームでは読み込めないため、Character Designerで開いて保存し直す。各シーンの地形、個体の座標、再出現の設定は従来どおりシーンのJSONで管理する。
