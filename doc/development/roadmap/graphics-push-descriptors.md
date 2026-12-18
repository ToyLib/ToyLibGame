# Vulkan 描画パイプラインの Push Descriptors 移行計画

起点は main の `5de5751a`。[前回の移行](push-descriptors.md)で PostEffect と Compute の set 0 を移行した。今回は描画ごとに変わる画像を set 1 に直接指定し、同じ画像を使う処理を同じ手順で読めるようにする。Phase 4 まで完了。各段階の結果は末尾の検証記録を参照。

## 採用範囲

[パイプラインレイアウトの制約](https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineLayoutCreateInfo.html)に従い、Push Descriptor 用のセットは各レイアウトで最大 1 個とする。GLSL の set・binding、Push Constants、ゲーム API、OpenGL の動作は維持する。

| パイプライン | Push する入力 | 通常のセットとしてバインドする入力 |
| --- | --- | --- |
| Sprite、UnlitQuad、RenderSurface、Particle 描画、Ocean | set 1 binding 0 の画像とサンプラー。Ocean は高さマップ | set 0 Scene |
| Mesh | set 1 BaseMap | set 0 Scene、set 3 ShadowMap |
| SkinnedMesh | set 1 BaseMap | set 0 Scene、set 2 BonePalette、set 3 ShadowMap |
| ShadowMesh、ShadowSkinnedMesh | なし | set 0 カスケード用 Scene、スキンありの場合のみ set 2 BonePalette |
| SkyDome、WeatherOverlay 系、UnlitWire、PointCloud | なし | 既存の Scene、Sky、Overlay のうち各シェーダーが使うもの |
| Fade | なし | なし |

Scene と ShadowMap はパス内で共有する。BonePalette は通常描画と影描画で扱いを揃える。Sky と Overlay は既存のフレーム別 UBO を維持する。これらは画像キャッシュ廃止への依存がなく、個別に Push 化しても共有管理が残る。ImGui と共有プールも対象外とする。

## Phase 0　移行前の比較基準

- VKPipelinePresets.cpp と VKRenderer_Draw.cpp を照合し、派生プリセット、頂点・フラグメント各段の参照、画像未指定時の白代替と描画スキップの条件を記録する。
- 固定カメラ・時刻・シードで、画像 A→B→A、白代替、加算・マスク、RTT、Ocean、Particle、静的・スキン付き Mesh と影を保存する。既存の Smoke で不足する組み合わせは小さな描画テストで補う。影は受け側も写す。
- 同一画像を繰り返す場合と多数の画像を切り替える場合で、同一条件の Release ビルドの描画回数と CPU 記録時間の中央値・上位 95 パーセンタイルを残す。高速化は採用条件に含めない。

## Phase 1　Sprite と UnlitQuad で実証

- VKBaseMapDescriptorCache から画像ビュー・サンプラー・レイアウトの解決を分離する。白画像は引き続き所有し、無効な入力で直前の画像を再利用しない。
- AddSet1_BaseMap を移行済みのプリセットだけ Push 用に切り替える。派生版も同時に変更し、VKRenderer_Descriptors.cpp の kFallbackPipelines から該当する通常セットの事前確保を外す。未移行分は残す。
- パイプラインを選択し、Scene をバインドしてから、共通関数で set 1 binding 0 を毎回 vkCmdPushDescriptorSet で記録する。画像情報の一時変数は呼び出し内で完結させる。
- UI とワールドの往復、同一フレームの画像切り替え、白代替、加算・マスクの画像一致を確認する。

## Phase 2　RenderSurface、Particle 描画、Ocean

- 同じ画像指定を 3 系統に適用する。Particle の Compute、Ocean の高さマップの参照ステージ、RTT のバリアとキャプチャ用 Scene 選択を維持する。
- RTT の描画直後のサンプリング、連続リサイズ、複数エミッターの停止・再開、高さマップの切り替えを比較する。GPU 実行中の画像やサンプラーを早期解放しないことを同期検証でも確認する。

## Phase 3　Mesh と影描画の空セットを整理

- Mesh と SkinnedMesh の set 1 を同時に移行する。通常セットは set 0 と、Mesh では set 3、SkinnedMesh では連続する set 2〜3 に分けてバインドする。最後に set 1 を Push する。
- ShadowSkinnedMesh は set 0 と 2 を別々にバインドする。未使用番号の空レイアウトは維持し、空の DescriptorSet の割り当てと GetOrCreateEmptySet、ClearEmptySetCache を利用箇所がなくなってから削除する。
- 静的・スキン付きの交互描画、複数の骨姿勢、影の有無とカスケード切り替え、RTT と通常描画の往復で画像と描画回数を比較する。

## Phase 4　キャッシュ撤去と回帰確認

- 全利用者の移行後、BaseMap のセット用プール、画像別・パイプライン別キャッシュ、代替セット、セットの遅延解放、再構築時のクリアを撤去する。白画像の生成・破棄と GPU 完了までの実リソース保持は独立して残す。ソース構成変更は CMake と Xcode に反映する。
- 画像の破棄・再生成、パイプライン再構築、リサイズ、終了・再起動を繰り返す。同期検証を有効にして各 Phase の基準画像と[前回の 7 フレーム](push-baseline/README.md)を再比較する。
- CMake の両対応・VK 専用で CTest と描画テスト、Xcode で両構成のビルドを確認する。Mac、Windows、Linux の結果は実測した環境ごとに記録する。
- 同一環境で画像差や検証エラーが出た場合は移行を止めて原因を切り分ける。記録時間が測定のばらつきを超えて継続的に悪化する場合は、対象を絞って再測定し、旧経路を残す管理コストも含めて採否を決める。

## 検証記録

### Phase 0

OniTaiji を含む Release の Makefiles ビルド（compile_commands.json 出力、PrepareRun 実行済み）で `python3 -B ../tests/Smoke/GraphicsBaseline.py` を実行する。計測用のソースと実行ファイルはビルド先にのみ生成する。PushBaseline.py とは同じ作業ファイルを使うため順番に実行する。

M4 Pro、KosmicKrisp 26.3.2 で Field の時刻を 1/60 秒刻みに固定。UI 256 枚を同一画像から 32 画像へ切り替え、A→B→A、白代替、加算・マスク、Ocean、RTT、Particle、Mesh、SkinnedMesh と影を含む。48・98・104 フレーム目（最後は影なし）の BGRA ハッシュをスクリプトに保存した。描画回数は順に 441・443・279、RTT は各 14。同期検証の有無で全画像が一致した。

Validation 無効で UI バケットの記録時間を各 40 フレーム計測。中央値 / p95 は同一画像で 217 / 259 µs、切り替え時で 216 / 257 µs。GPU 実行時間は含まない。

### Phase 1〜3

- Phase 1 で Sprite と UnlitQuad の派生版、Phase 2 で RenderSurface、Particle 描画、Ocean を移行した。画像の指定がなければ白を使い、指定された画像に有効な Vulkan ビューまたはサンプラーがなければ描画をスキップする。
- Phase 3 で Mesh と SkinnedMesh を移行し、AddSet1_BaseMap で Push 用レイアウトを指定するようにした。Mesh の set 2 と ShadowSkinned の set 1 は空レイアウトだけ残し、空セットの確保・キャッシュ・解放を削除した。
- 各段階で Field の 3 フレームが全画素一致し、同期検証エラーなし。Phase 2 では OverlaySmoke と PointComputeSmoke でリサイズ、エミッターの停止・再開も確認した。

### Phase 4

全 7 系統で BindTextured を使い、PostEffect と BaseMap の画像指定は vkutil::CmdPushSampledImage に集約した。専用プール、キャッシュ、Texture のアンロード通知を撤去。GPU ハンドルの遅延破棄と白画像の生成・破棄は維持した。Scene、Sky、Overlay、BonePalette、ShadowMap、ImGui は従来の管理を継続する。

| Mac での検証 | GL・VK 両対応 | VK 専用 |
| --- | --- | --- |
| CMake Debug の CTest | 20/20 | 20/20 |
| Xcode Debug | 成功 | 成功 |
| PointComputeSmoke、OverlaySmoke、FirstLightSmoke | GL・VK とも全件成功 | VK 全件成功 |

Release の VK で Field の 3 枚と First Light の 7 枚が移行前と全画素一致。Field の描画回数も一致した。最後の比較画像の後で同一 Texture への転送を 8 回（うち 4 回は明示的に Unload）、ウィンドウサイズの変更を 2 回実行した。Vulkan の同期検証エラーなし。Windows と Linux は未検証。

### UI の記録時間と採用判断

Phase 0 の単発測定は実行ごとのばらつきが大きいため、ビルドを止め、同じ Mac で移行前の実行ファイルと移行後の実行ファイルを交互に比較した。前・後・後・前・前・後の順と、その逆順で各版 6 回。検証レイヤーを無効にし、各回の 11〜50、61〜100 フレーム目から条件ごとに 240 サンプルを集計した。全実行で 3 枚の画像が一致した。

| 追加した UI スプライト 256 枚の条件 | 移行前の中央値 / p95 | 移行後の中央値 / p95 | 中央値の差 |
| --- | --- | --- | --- |
| 同一画像 | 113.3 / 184.5 µs | 141.7 / 242.4 µs | +28.4 µs |
| 32 画像を切り替え | 158.5 / 248.1 µs | 216.1 / 291.9 µs | +57.6 µs |

測定対象は Field の既存 UI を含む DrawBucket_UI の CPU 記録時間。両方の実行順で中央値が増加した。Sprite でも Scene の bind と画像の Push が別のコマンドになったが、各処理の寄与は切り分けていない。フレーム全体の時間や他の GPU への影響はこの測定からは判断できない。

Sprite だけを旧方式に戻すと専用プール、キャッシュの無効化、セットの再利用待ちが再び必要になる。今回の負荷では中央値の増加が 0.06 ms 未満であり、描画結果の一致と管理の簡素化を優先して 7 系統すべてに採用する。大量の UI がボトルネックとなる場合は、同じ状態で連続する Sprite の描画をまとめる方法を別途検討する。
