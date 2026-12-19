# AudioSystem 設計整理

main 14b4bf31 から codex/audio-system で実施。SoundMixer の公開操作と OpenAL を維持し、リソース、再生状態、デバイスの寿命を分ける。

| 段階 | 実施内容 | 確認事項 |
|---|---|---|
| Phase 0 | 呼び出し元と終了順を調査し、回帰テストを追加 | シーン曲、割り込み、試聴と復帰、2D・3D・追従音、キャッシュ回収 |
| Phase 1 | AudioDevice、AudioSource とリスナー更新の分離 | 初期化失敗、終了順、所有権と解放 |
| Phase 2 | MusicPlayer と MusicStream を分離し、各ストリームに専用のデコーダを持たせる | 試聴、割り込み、シーンの優先順、同曲継続、フェードとループ |
| Phase 3 | SoundEffectPlayer と SoundComponent で再生処理を共有 | 定位、音量、有効設定、再生中のバッファ保持 |
| Phase 4 | F7 の Audio タブ、利用ガイド、統合テスト | 再生状況と実際の状態の一致、ゲームと Studio の互換性 |

各段階でビルドと対象テストを実行し、個別にコミットする。別バックエンド、専用スレッド、ソースプール、エフェクト、クロスフェード、Audio Bus、非同期ロードは対象外。
