# FirstLight の GL・VK 性能比較と macOS の描画先取得待ち

2026-12-19、[Phase 4](gpu-programming.md) の 436e3415 に [OpenGL 描画の統一](../../../Game/FirstLight/README.md) を加えた時点の記録。

**この Mac では VSync OFF が有効でも、Vulkan のフレーム間隔は画面提示の影響を受けた。** Release の GPU 計算・GPU 描画で追跡すると、平均 8.32 ms のうち 6.35 ms を Metal の描画先取得に費やした。平均 FPS だけで重力計算の処理能力や他 OS での API の優劣は判断できない。

## 描画方式を揃えた後の比較

Apple M4 Pro、macOS 27.3、1280 × 720、表示倍率 1、36,000 粒子。アプリの FPS 制限は 0、GL の swap interval は 0、VK は IMMEDIATE。シード 42、初期視点固定、自動周回なし、渦の強調と HUD は有効。

- CPU 画像は CPU で投影から合成まで行い、画像の転送と画面表示に各 API を使う。
- GL の GPU 描画は CPU で投影し、OpenGL 4.1 の頂点・フラグメントシェーダーで加算、ぼかし、露出調整を行う。
- VK の GPU 描画は投影から合成まで Compute Shader で行う。CPU 計算時は星のデータを毎フレーム転送する。GPU 計算時は星や重力場を GPU に保持する。
- 現行の GL に GPU 重力計算はない。CPU 画像に切り替えると VK でも CPU 計算になる。

[性能比較の全 4,800 フレーム](firstlight-samples.csv) を集計した。時間の単位は ms。P95 は小さい順に並べた 480 件のうち 456 番目。平均 FPS はフレーム数を合計秒数で割った値。

| ビルド | API | 重力 | 描画 | 平均 FPS | 平均時間 | 中央値 | P95 |
|---|---|---|---|---:|---:|---:|---:|
| Release | GL | CPU | CPU | 237.3 | 4.21 | 3.58 | 6.66 |
| Release | GL | CPU | GPU | 244.3 | 4.09 | 3.55 | 6.74 |
| Release | VK | CPU | CPU | 123.0 | 8.13 | 4.24 | 19.97 |
| Release | VK | CPU | GPU | 124.4 | 8.04 | 3.53 | 19.90 |
| Release | VK | GPU | GPU | 119.3 | 8.38 | 3.41 | 20.72 |
| Debug | GL | CPU | CPU | 35.2 | 28.40 | 27.26 | 33.81 |
| Debug | GL | CPU | GPU | 78.6 | 12.73 | 12.41 | 17.60 |
| Debug | VK | CPU | CPU | 22.1 | 45.34 | 45.29 | 47.37 |
| Debug | VK | CPU | GPU | 81.5 | 12.27 | 11.93 | 14.26 |
| Debug | VK | GPU | GPU | 120.2 | 8.32 | 4.07 | 20.46 |

Release では GL の両方式の試行別 FPS が一部重なる。VK は 3 方式とも 120 FPS 前後で、GPU 計算時の中央値と P95 の差が大きい。Debug の VK では GPU 描画を固定して重力計算を GPU に移すと平均 81.5 から 120.2 FPS に上がった。

## Vulkan の待ち時間を切り分ける

Release で別途 [同期調査の全 4,800 フレーム](firstlight-vsync.csv) を記録した。最大 60 Hz の画面で、VSync ON は FIFO と CAMetalLayer.displaySyncEnabled=true、OFF は IMMEDIATE と false を実測した。標準はスワップチェーン画像 3 枚、同時進行 2 フレーム。以下は各条件を個別に走らせた結果で、計測処理も含む。

| CSV の case | 標準の GPU 計算・GPU 描画からの変更 | 平均 FPS | 平均 submit (ms) | うち nextDrawable (ms) |
|---|---|---:|---:|---:|
| traceOn | VSync ON | 59.88 | 14.69 | 未計測 |
| traceOff | VSync OFF | 121.42 | 6.31 | 未計測 |
| traceCPU | CPU 計算・CPU 画像 | 120.01 | 4.50 | 未計測 |
| traceStill | 星の更新と画像再生成を停止、表示は継続 | 120.33 | 7.56 | 未計測 |
| testBase | OFF で Metal の計測を追加 | 124.09 | 6.25 | 5.92 |
| testRepeat | testBase の再測定 | 120.15 | 6.58 | 6.35 |
| testStill | testBase で更新と再生成を停止 | 121.97 | 7.49 | 7.27 |
| testTwo | 画像 2 枚 | 136.53 | 5.32 | 4.94 |
| testThree | 同時進行 3 フレーム | 124.96 | 6.10 | 5.68 |
| testAsync | MVK_CONFIG_SYNCHRONOUS_QUEUE_SUBMITS=0 | 124.29 | 0.006 | 対応付け対象外 |

testRepeat の平均フレーム時間は 8.323 ms。更新 1.410 ms、フレームフェンス待ち 0.001 ms、vkAcquireNextImageKHR 0.013 ms、画像フェンス待ち 0.062 ms、vkQueueSubmit 6.578 ms、vkQueuePresentKHR 0.015 ms だった。抜粋のため合計はフレーム時間と一致しない。

送信中に呼ばれた [CAMetalLayer.nextDrawable](https://developer.apple.com/documentation/quartzcore/cametallayer/nextdrawable%28%29) が空き描画先を待つ時間は平均 6.348 ms で、送信時間の約 96% を占める。CSV の next_drawable_within_submit_ms は submit_ms の内数。非同期送信では呼び出しと同一フレームの対応を取っていない。送信関数が早く戻っても、全体の FPS に大きな改善はなかった。

traceOff の連続 2、4、6 フレームの合計時間の中央値は 16.66、33.35、49.98 ms。短いフレームと長いフレームが交互に現れ、平均すると画面の 1 更新周期に約 2 フレーム進んでいる。描画先が再利用可能になるタイミングとの関連が考えられる。OS 内部の解放規則や、MoltenVK 固有の上限があるかは未確認。画面が毎秒 120 枚表示したことも意味しない。

画像を 2 枚にした試行でも P95 は 20.61 ms。補足として、別の Metal 単体アプリで画面クリアと提示だけを行うと同期 OFF で約 61 FPS だった。提示経路が異なり、同じ 120 FPS は再現しなかった。macOS の追加調査はここで区切り、本体の同期設定は変更していない。

## Windows・Linux での比較手順

1. OS、GPU、ドライバー、画面の Hz、ウィンドウの解像度、ビルド種別を記録する。Vulkan はネイティブドライバーを使い、実際の present mode、画像数、同時進行フレーム数を記録する。
2. CPU で同じ初期状態を 460 ステップ進めた T+11.5 秒を各試行の開始点とする。視点は yaw 0.25、pitch 0.82、distance 10。通常の実時間追従を計測時だけ固定 1 ステップ（1/40 秒）に置き換える。
3. 最初の 20 フレームを除き、481〜640 ステップ目の 160 フレームを採る。各 API で方式の開始順を巡回させて 3 回ずつ測る。停止試験では初回の描画後にステップを進めず、同数の表示フレームを採る。
4. SDL_GetTicksNS で UpdateGame 開始から次の開始までを frame_ms とする。update_game_ms（同期調査では update_ms）は CPU 側の UpdateGame 呼び出し時間。GPU 単体の実行時間が必要な場合は別にタイムスタンプクエリを使う。
5. VK の ON/OFF と静止表示を比較し、待ちが出る API と P95 を調べる。Metal 専用の列は空欄でよい。異なる GPU 間の差にはハードウェアの影響も含まれる。

計測には一時ビルドを使用した。通常の FirstLightSmoke は画像・粒子の回帰テストで、上記のベンチマーク処理は含まない。
