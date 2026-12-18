# Phase 0 移行前の比較基準

2026-12-19、fd14d8fc の描画実装。Apple M4 Pro、KosmicKrisp（Mesa 26.3.2）、Vulkan 1.4、1280 × 720、BGRA8 UNORM。First Light のシード 42、36,000 粒子、初期視点固定。176 フレーム目まで毎フレーム 5 ステップ進め、その後は時間を止めた。

| フレーム | 参照画像 | 確認点 |
|---|---|---|
| 96 | [T+12](96.png) | GPU 計算・描画 |
| 176 | [T+22](176.png) | GPU 計算・描画 |
| 180 | [CPU IMAGE](180.png) | CPU への切り替え |
| 184 | [GPU 復帰](184.png) | 渦の強調なし |
| 186 | [背景・効果なし](184.png) | 184 と全画素一致 |
| 188 | [1 段](188.png) | Grayscale 1.0 |
| 192 | [2 段](192.png) | Grayscale 1.0 → Sepia 1.0 |

通常の銀河は PostEffect の後に UI として描かれる。比較用ビルドだけ 185 フレーム目から銀河を Background2D に移し、HUD は UI に残した。効果を有効にした 2 条件の画像はそれぞれ異なる。再実行では 7 フレームとも対応する PNG を BGRA8 に戻した結果とバイト単位で一致した。別 GPU や異なるフォント環境での完全一致は前提にしない。

## 再現手順

Game/ActiveGames.txt で FirstLight を選択し、macOS の Unix Makefiles、Python 3、FFmpeg を使用する。ビルド先の設定は 1280 × 720 にする。

```sh
cmake -S . -B build-release -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build-release --target PrepareRun -j 8
(cd build-release && python3 ../tests/Smoke/PushBaseline.py)
cmake -S . -B build -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target FirstLightSmoke PointComputeSmoke -j 8
(cd build && ./FirstLightSmoke VK && ./PointComputeSmoke VK && ./PointComputeSmoke GL)
```

比較スクリプトはビルド先に計測用のソースのコピーを生成して別の実行ファイルにリンクする。対象のコードや CMake のリンク形式が変わった場合は挿入箇所を確認する。Vulkan 検証時は VK_LAYER_KHRONOS_validation を有効にし、VK_LAYER_ENABLES に VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT を設定する。実行ログでも VUID と同期エラーを確認する。

## 計算と描画の確認

- FirstLightSmoke の T+12 の可視星数は GPU・CPU とも 35,816。RGB 平均誤差は T+12 で 0.00508572、T+22 で 0.00612305（判定値 0.1 未満）。
- PointComputeSmoke は 0、1、63、64、65 点で検証した。VK では連続 Dispatch 後のバッファを CPU の期待値と比較。点列がある安定時の描画回数は VK で 4 回以上、GL で 3 回以上。片方のエミッターだけを停止すると 1 回減り、再開で復帰。Reset 後も再開して復帰した。VK の Reset 直前はテストで WaitIdle を呼ぶため、処理中のリセットに対する安全性は別途確認が必要。
- GL・VK とも初期化から終了まで 2 回成功。VK の同期検証でエラーなし。CTest は 20 件成功。
