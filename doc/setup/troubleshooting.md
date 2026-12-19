# 起動できないとき

[環境構築](README.md) · [作品の選択](launcher.md)

一覧が空でも初回は正常です。「次回のビルド」自体がなければ、作業ディレクトリに Game と Sandbox があるか確認します。

## ビルドや起動でエラーが出る場合

- `glslc was not found` が出たら、shaderc（Windows・macOS）または `glslc`（Linux）がインストールされているか確認します。macOS・Linux では `glslc --version` で確認できます。
- Windows で `VCPKG_ROOT` が見つからない場合は、現在の PowerShell で `Test-Path "$env:TOYLIBGAME_VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"` が `True` になることを確認し、`cmake --preset windows -A x64` を実行します。
- 実行時にシェーダーや設定が見つからない場合は、OS 別の手順で `PrepareRun` を実行し、リポジトリのルートから起動します。シェーダーのコンパイルも必要なときは `PrepareRun` を使います。設定やアセットの再コピーだけなら `CopyRuntimeResources` ターゲットを使えます。
