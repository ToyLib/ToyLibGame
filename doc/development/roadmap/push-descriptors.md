# Vulkan Push Descriptors 移行計画

起点は main の `10ad3666`（Vulkan 1.4）。[Phase 0 の比較基準](push-baseline/README.md)を記録済み。Phase 4 まで完了。Mac での回帰確認を経て PostEffect と Compute の set 0 に採用した。

描画や Dispatch の直前に、どの入力からどの出力へ処理するかをコード上で追えるようにする。採用の判断基準は、割り当て・更新・解放に必要な状態と分岐が減り、出力が変わらないこと。FPS の改善は完了条件に含めない。

## 対象と境界

- PostEffect と Compute の set 0 を対象とする。Scene Uniform、BaseMap のキャッシュ、ShadowMap、BonePalette、ImGui は従来の DescriptorSet を維持する。共有の DescriptorPool は残す。
- 既存の GLSL、set と binding の番号、Push Constants、ゲームと ToyGen の公開 API、OpenGL の動作を維持する。
- Push Descriptor はバッファや画像の所有権を持たない。コマンド記録までの参照保持、GPU 完了までのリソース寿命、バリアは引き続き必要。遅延実行のキューには一時配列へのポインタを渡さない。
- 各段階でビルド可能な状態を保ち、個別にコミットする。共通化は実際に重複した箇所に限る。

## Phase 0　比較基準を残す

- 移行前に同じ端末・解像度・シードで PostEffect の無効、1 段、2 段の画像を保存する。上下の向きが判別でき、各段の効果が異なるシーンを選ぶ。
- First Light の固定時刻の画像と可視星数、PointComputeSmoke の出力と描画回数、Particle の開始・停止・リセットを確認する。既存テストで不足するケースは先に追加する。
- 完了条件は同じ入力を再現でき、Validation Layer の同期検証を含めて既存の問題と移行による差を区別できること。

## Phase 1　PostEffect で最小構成を検証する

- VKRenderer_Swapchain で Vulkan 1.4 の pushDescriptor を確認・有効化し、maxPushDescriptors を確認する。既存の Vulkan 1.3 機能の設定を維持する。
- 対象のセットレイアウトだけに VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT を指定する。パイプラインレイアウト当たり最大 1 セットという[仕様上の制約](https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineLayoutCreateInfo.html)を守る。
- VKRenderer_PostEffect で各段の入力画像とサンプラーを検証し、パイプラインを選んだ後に vkCmdPushDescriptorSet で指定する。各段で必要な全 binding を書く。入力が無効なら以前の状態で描画しない。
- mPostEffectSets、更新関数、割り当て用のレイアウト参照と再作成処理を整理する。共有プールの他用途に影響させない。
- 完了条件は基準画像との一致、リサイズ・効果切り替え・再起動後の正常描画。最初の段の Y 反転と中間画像の取り違えを重点的に確認する。

### Phase 1 検証結果

Apple M4 Pro、KosmicKrisp で [Phase 0](push-baseline/README.md) の 7 フレームと全画素一致。PostEffect と PostEffectMid は同じプリセットを使い、各段で set 0 の binding 0 に入力を記録する。フレーム数 × 2 の固定セット、レイアウトの保持、初期化・再作成時のセット割り当てを削除した。

CMake の両対応版で CTest 20 件、VK の OverlaySmoke（2 段描画中に 2 回リサイズ）、PointComputeSmoke、FirstLightSmoke と GL の OverlaySmoke が成功。別プロセスでも VK の初期化と描画を確認し、同期検証エラーなし。Xcode の VK 専用ビルドも成功。Windows・Linux は未検証。

## Phase 2　ComputeProgram へ適用する

- VKComputePipeline と RecordComputeDispatch にストレージバッファ指定の経路を追加する。Particle と PointCompute の既存経路はこの段階では維持する。
- ComputeProgramComponent の Reset からセットの確保・更新を外す。Dispatch の記録時に最大 4 本のバッファと範囲から書き込み情報を組み立てる。Reset 前の予約済み処理が新しいバッファを誤って参照しないようにする。
- 完了条件は FirstLightSmoke の画像・可視星数が基準を満たし、連続 Dispatch、Reset、CPU/GPU 切り替え、終了時の検証に通ること。固定セットの再利用より複雑になった場合は、この段階で採用を再検討する。

### Phase 2 の結果

ComputeProgram は予約したバッファと範囲から、記録時に最大 4 本の書き込み情報を組み立てる。デバイス選択時に maxPushDescriptors が 4 以上であることを確認する。Reset 時に古い予約を取り消し、セットの割り当て・更新を削除した。FirstLightSmoke と基準画像 7 枚の比較に合格した。

## Phase 3　PointCompute と Particle の入出力を整理する

- VKPointCompute、VKParticleBackend の順に移行する。読み書きに使うバッファを予約時に確定し、A→B、B→A のセットを保持する処理を外す。描画側が参照する最新の出力とバリアの対象を一致させる。
- 完了条件は奇数回・偶数回の更新、同一フレーム内の連続更新、粒子数の境界、複数エミッター、リセット後の結果が正しいこと。全利用者の移行が済んだ場合だけ旧 Compute 用バインド経路を削除する。

### Phase 3 の結果

PointCompute は予約時と記録済みの読み出し位置を分け、同じフレームに連続予約しても入出力が交互に切り替わる。Particle も予約時に入出力を確定する。両者の往復用セットと旧バインド経路を削除し、Compute の遅延解放対象はバッファとパイプラインに絞った。

PointComputeSmoke で 0、1、63、64、65 点、連続更新、複数エミッターの停止・再開とリセットを確認した。リセット直前の明示的な WaitIdle を外しても同期検証に通った。

## Phase 4　回帰確認と採用範囲の確定

- CMake の両対応版と Vulkan 専用版で自動テストを実行し、Xcode でもビルドする。VK の同期検証、GL の描画、OverlaySmoke、FirstLightSmoke、PointComputeSmoke を確認する。
- Mac の KosmicKrisp、Windows の Intel 125H、Linux の Radeon 760M について実施済みと未検証を区別して記録する。
- 移行前後の画像差、残ったセットとその理由、削除できた状態・初期化・解放処理を記録する。管理が簡潔になった箇所だけを採用する。

### Phase 4 の結果

Apple M4 Pro、KosmicKrisp で次の結果を得た。Windows の Intel 125H と Linux の Radeon 760M は未検証。

| 構成 | CMake Debug の CTest | Xcode Debug | OverlaySmoke・FirstLightSmoke・PointComputeSmoke |
| --- | --- | --- | --- |
| GL・VK 両対応 | 20/20 | 成功 | GL・VK とも全件成功 |
| VK 専用 | 20/20 | 成功 | VK 全件成功 |

- VK の同期検証でエラーなし。OverlaySmoke は 2 段の効果を適用中に 2 回リサイズした。
- Release の VK で Phase 0 の 7 フレームと全画素一致。First Light の T+12 の可視星数は CPU・GPU とも 35,816。CPU・GPU 間の RGB 平均誤差は T+12 で 0.00508572、T+22 で 0.00612305 と移行前と同じだった。
- Phase 0 からの ToyLib 内の差分は 107 行追加、421 行削除。PostEffect と Compute ではセットの管理を廃止できた。Scene Uniform、ShadowMap、BonePalette は複数の描画で共有し、BaseMap はキャッシュを再利用するため従来のセットを維持する。ImGui も専用の管理経路を維持し、共有プールは残す。
