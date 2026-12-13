# ToyGen 開発ルール

- 作品を先に作り、複数の作品で使える機能を公開 API にする。公開 API の入口は `ToyGen/ToyGen.h`。
- 標準表示は手続き生成にする。任意のアセットパスは外観として扱い、シミュレーションの状態と分ける。
- ToyLib の既存機能を再利用する。ToyLib、ToyKit、既存プロジェクトの変更や新規外部依存の追加は、対象・理由・影響を示して承認を得る。
- Codex と Claude Code が共通の仕様、検証手順、設計判断を参照できるようにする。公開 API を変えたときは該当する文書を更新する。
- ビルド、実行、描画確認の結果を、実施できた OS とバックエンドごとに記録する。

入口は [README](README.md)。API は [SPEC](../doc/reference/toygen/README.md)、責務は [ARCHITECTURE](../doc/development/architecture/toygen.md)、理由は [DECISIONS](../doc/development/design/toygen.md) を参照。
