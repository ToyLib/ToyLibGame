# マニュアルの編集と検証

## 読者と到達点

- 環境構築はクローン直後から始める。未選択の一覧から既存作品を選び、再ビルド後に起動できれば完了。
- RAW は C++ の関数とクラスを読める人向け。素材不要の CatchBar で 10 秒以内に 3 回止めるゲームを作り、StarRelayRaw で立体空間の実装へ進む。
- Studio は初回のコード入力を不要にする。MyGame で制限時間内に師匠に話しかけ、配置とルールを変え、StarRelay と比較する。
- API は疑問を解くための索引。機能、宣言、使用条件、失敗時と寿命、確認方法に触れる。実装の経緯とベンチマークは development に残す。

## 執筆時の約束

初出では作品 ID（フォルダ名）と表示名を分ける。操作名は画面表記に合わせる。シェルの開始位置はリポジトリ直下。初心者向けには「変更する場所、操作、期待する結果、失敗時の確認」を一組にする。
章を飛ばしても前提が分かるように、入口と完成コードを示す。サンプルはソースを正本とし、抜粋を貼り付け可能な完成コードと混同させない。教材の検証に個人の ActiveGames.txt を使わない。

## 更新時

公開 API を変えたら索引と説明、該当する教材・テンプレート、関連する Designer の手順を照合する。履歴にある古い名前を入門章に持ち込まない。検証した構成を記録し、他 OS での実行を推測で補わない。

## 検証コマンド

CMake の通常の依存関係と Python 3 を用意します。以下は macOS・Linux の例です。Windows の複数構成ビルドではビルドに `--config Debug`、CTest に `-C Debug` を付けます。

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --target ManualCheck
ctest --test-dir build -R Manual --output-on-failure
```

- ManualCheck は Catch Bar、StarRelayRaw、生成テンプレートのテスト実行ファイルをビルドします。ToyLib 13 章と ToyKit 1〜4 章の include で始まる例、Meadow、Signal Tap、Sphere Demo もコンパイルします。コード片と起動可能な教材の区別は章ごとに確認してください。
- ManualRound はウィンドウを開かず、得点・連打・再挑戦・失敗を検査します。ManualLinks はローカルの Markdown リンク、画像と見出しを検査します。外部サイトは対象外です。ManualIndex は生成結果を照合します。ヘッダーの追加時は `python3 tools/Scripts/manual_index.py` で更新し、差分を確認します。
- Python がない場合、ManualRound のみ登録されます。ゲームを通常ビルドするだけなら Python は不要です。

描画は別途確認します。通常のビルド出力にリソースがあることを確認し、macOS では build に移動して `./tests/ManualSmoke GL`、`./tests/ManualSmoke VK`、`./tests/StarRelayRawSmoke`、`./StarterSmoke` を実行します。自動終了するため、実際の操作は各教材の手順でも試してください。
