# Windows でビルドする

[取得手順](README.md)を済ませ、リポジトリ直下から進めます。


## ツールとライブラリをインストールする

Visual Studio Installer で Visual Studio 2026 の「C++ によるデスクトップ開発」を選び、MSVC の x64 用ビルドツールと Windows SDK をインストールします。Windows 用プリセットには CMake 4.2 以上が必要です。 [CMake の Visual Studio 18 2026 ジェネレーター](https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2018%202026.html)

PowerShell で vcpkg を用意し、x64 用の依存ライブラリをインストールします。下の例はユーザーディレクトリに vcpkg を配置します。既に vcpkg がある場合は、そのディレクトリを `TOYLIBGAME_VCPKG_ROOT` に設定します。 [vcpkg のセットアップ手順](https://learn.microsoft.com/en-us/vcpkg/get_started/get-started-packaging)

```powershell
git clone https://github.com/microsoft/vcpkg.git "$env:USERPROFILE/vcpkg"
$env:TOYLIBGAME_VCPKG_ROOT = "$env:USERPROFILE/vcpkg"
& "$env:TOYLIBGAME_VCPKG_ROOT/bootstrap-vcpkg.bat"
& "$env:TOYLIBGAME_VCPKG_ROOT/vcpkg.exe" install sdl3 sdl3-image sdl3-ttf openal-soft shaderc vulkan --triplet x64-windows
```

`$env:TOYLIBGAME_VCPKG_ROOT` は現在の PowerShell に適用されます。別のターミナルや IDE からビルドする場合は、Windows のユーザー環境変数にも同じ値を設定し、対象のアプリを起動し直してください。

## ビルドして起動する

リポジトリのルートに戻り、Windows 用プリセットで構成します。

```powershell
cmake --preset windows -A x64
cmake --build --preset windows-debug-run
.\build\Debug\GameApp.exe
```

Release 版は、リポジトリのルートで `cmake --build --preset windows-release-run` を実行します。出力先は `build/Release/` です。起動するときは、リポジトリのルートを作業ディレクトリにします。


ランチャーが開いたら [最初の作品を選択](launcher.md)。エラーが出たら [対処法](troubleshooting.md)。
