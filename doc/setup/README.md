# 開発環境のセットアップ

[ドキュメント総合目次](../README.md)

リポジトリを取得し、利用する OS の手順でゲーム一覧が表示されるところまで確認します。

- [Windows](#windows)
- [macOS](#macos)
- [Linux](#linux)

## リポジトリの取得

ToyLib Studio のリポジトリをクローンします。

```sh
git clone https://github.com/ToyLib/ToyLibStudio.git
cd ToyLibStudio
```

Vulkan バックエンドには Vulkan 1.4 以上のローダーとドライバーが必要です。初期化時に `dynamicRendering`、`synchronization2`、`shaderDemoteToHelperInvocation`、`maintenance4`、`pushDescriptor` を確認して有効化します。Vulkan 1.3 以前のドライバーでは、両対応ビルドで OpenGL を選択してください。

ビルドには Vulkan 1.4 以上のヘッダーが必要です。本体と作品の Vulkan シェーダーは GLSL 460 で記述し、SPIR-V 1.6 で出力します。CMake・Xcode ともに `--target-env=vulkan1.4 --target-spv=spv1.6` を扱える `glslc` が必要です。

ビルドには C++20 対応コンパイラと CMake が必要です。既定では CMake は OpenGL・Vulkan とその開発ファイルを参照し、Vulkan シェーダーのコンパイルに shaderc の `glslc` を使います。SDL3、SDL3_image、SDL3_ttf、OpenAL は以下の手順でインストールします。glad、stb_vorbis、nlohmann/json、Dear ImGui はリポジトリに含まれています。Dear ImGui は `ToyKit/External/imgui` にあり、ToyLib・ToyGen だけをビルドするときはコンパイルされません。

モデルの読み込みには同梱の cgltf を使います。

ToyLib と Studio が対応するモデル形式は glTF 2.0（`.gltf` / `.glb`）です。既存プロジェクトで OBJ・DAE などを使っている場合は、次の手順で移行してください。

1. 元の制作ツールや Blender から glTF 2.0 で書き出します。`.gltf` の場合は外部バッファや画像の相対位置を保って配置します。
2. 地形・キャラクター・オブジェクト定義のモデルパスを更新します。`Studio/Objects` の相対パスを配置 ID に使うシーンでは、配置済みの ID も新しい拡張子に更新します。
3. Studio で位置・向き・縮尺とテクスチャを確認します。アニメーション付きモデルはクリップ名と再生動作も確認します。

以下の手順では `PrepareRun` ターゲットで `GameApp` をビルドし、実行に必要なシェーダーや設定、アセットを出力先にコピーします。起動コマンドはリポジトリのルートで実行します。初回はツールだけが使えます。ゲームを起動するには「ビルド対象を選択」で作品を選び、ランチャーを終了してから同じ手順で再ビルドしてください。

## Vulkan 専用ビルド

全 OS で `TOY_ENABLE_OPENGL` の既定値は ON です。OFF にすると OpenGL の開発ファイル、GLAD、GL 描画実装、ImGui の OpenGL バックエンドが不要になります。CMake では過去にコピーした GL シェーダーが混ざらないよう、専用のビルド先を使います。

```sh
cmake -S . -B build/vk-only -DTOY_ENABLE_OPENGL=OFF
cmake --build build/vk-only --target PrepareRun
```

Xcode ではプロジェクトの Build Settings で `TOY_ENABLE_OPENGL` を `NO` にするか、次のようにビルド時だけ上書きします。既定値は [RenderBackends.xcconfig](../../cmake/RenderBackends.xcconfig) で定義しています。

```sh
xcodebuild -project ToyLibStudio.xcodeproj -scheme ToyLibStudio -configuration Debug TOY_ENABLE_OPENGL=NO build
```

専用ビルドではランチャーの起動ボタンは VK のみになり、設定画面のバックエンドは VK 固定です。保存済みの `renderer_backend` が `GL` でも設定値を変更せず、直接起動を含め Vulkan を使います。Vulkan が利用できない環境では起動できません。両対応に戻すには CMake では `-DTOY_ENABLE_OPENGL=ON`、Xcode では `YES` を指定します。

## Windows

### ツールとライブラリをインストールする

Visual Studio Installer で Visual Studio 2026 の「C++ によるデスクトップ開発」を選び、MSVC の x64 用ビルドツールと Windows SDK をインストールします。Windows 用プリセットには CMake 4.2 以上が必要です。 [CMake の Visual Studio 18 2026 ジェネレーター](https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2018%202026.html)

PowerShell で vcpkg を用意し、x64 用の依存ライブラリをインストールします。下の例はユーザーディレクトリに vcpkg を配置します。既に vcpkg がある場合は、そのディレクトリを `TOYLIBGAME_VCPKG_ROOT` に設定します。 [vcpkg のセットアップ手順](https://learn.microsoft.com/en-us/vcpkg/get_started/get-started-packaging)

```powershell
git clone https://github.com/microsoft/vcpkg.git "$env:USERPROFILE/vcpkg"
$env:TOYLIBGAME_VCPKG_ROOT = "$env:USERPROFILE/vcpkg"
& "$env:TOYLIBGAME_VCPKG_ROOT/bootstrap-vcpkg.bat"
& "$env:TOYLIBGAME_VCPKG_ROOT/vcpkg.exe" install sdl3 sdl3-image sdl3-ttf openal-soft shaderc vulkan --triplet x64-windows
```

`$env:TOYLIBGAME_VCPKG_ROOT` は現在の PowerShell に適用されます。別のターミナルや IDE からビルドする場合は、Windows のユーザー環境変数にも同じ値を設定し、対象のアプリを起動し直してください。

### ビルドして起動する

リポジトリのルートに戻り、Windows 用プリセットで構成します。

```powershell
cmake --preset windows -A x64
cmake --build --preset windows-debug-run
.\build\Debug\GameApp.exe
```

Release 版は、リポジトリのルートで `cmake --build --preset windows-release-run` を実行します。出力先は `build/Release/` です。起動するときは、リポジトリのルートを作業ディレクトリにします。

## macOS

### ツールとライブラリをインストールする

Xcode Command Line Tools が未導入の場合は、ターミナルで `xcode-select --install` を実行します。Homebrew を用意し、次のコマンドで依存ライブラリをインストールします。[Homebrew](https://brew.sh/) · [Mesa](https://formulae.brew.sh/formula/mesa)

```sh
brew install cmake sdl3 sdl3_image sdl3_ttf openal-soft shaderc vulkan-loader vulkan-headers mesa
```

Apple Silicon の arm64 ビルドで Vulkan を使う場合は、macOS 26 以降と Mesa の KosmicKrisp が必要です。起動時にドライバー ID で選択するため、MoltenVK はインストールしたままで構いません。ログの `[VKRenderer] Driver: KosmicKrisp` で確認できます。KosmicKrisp が利用できない場合は Vulkan の初期化に失敗します。以前に `VK_DRIVER_FILES` や `VK_ICD_FILENAMES` で他のドライバーに限定していた場合は、その設定を解除してください。

### ビルドして起動する

```sh
cmake -S . -B build
cmake --build build --target PrepareRun
./build/GameApp
```

## Linux

### ツールとライブラリをインストールする

C++20 対応の GCC または Clang、CMake、OpenGL と Vulkan の開発ファイル、OpenAL、`glslc` を用意します。

#### Debian 系（APT）

以下は Debian 13 など、SDL3 系の開発パッケージを提供している APT 環境の例です。 [Debian の SDL3 パッケージ一覧](https://packages.debian.org/search?keywords=libsdl3&searchon=sourcenames) · [Debian の glslc パッケージ](https://packages.debian.org/trixie/glslc)

```sh
sudo apt update
sudo apt install build-essential cmake libgl-dev libvulkan-dev glslc libopenal-dev
sudo apt install libsdl3-dev libsdl3-image-dev libsdl3-ttf-dev
```

#### CachyOS（pacman）

```sh
sudo pacman -Syu --needed base-devel cmake libglvnd vulkan-headers vulkan-icd-loader shaderc \
  openal sdl3 sdl3_image sdl3_ttf
```

`glslc` は `shaderc` に含まれます。Vulkan で起動する場合は、GPU に対応する Vulkan ドライバーも必要です。 [shaderc のファイル一覧](https://archlinux.org/packages/extra/x86_64/shaderc/files/) · [Vulkan ドライバー一覧](https://archlinux.org/packages/extra/x86_64/vulkan-icd-loader/#pkgdeps)

#### SDL3 系のパッケージがない場合

不足するライブラリのソースを下表のディレクトリに配置します。各ディレクトリの直下に `CMakeLists.txt` がある状態で構成すると、ToyLib の CMake がシステムパッケージの見つからなかったライブラリをソースからビルドします。SDL3_image と SDL3_ttf は、使用する SDL3 と互換性のあるリリースを選んでください。

| ライブラリ | ソースの配置先 |
|---|---|
| [SDL3](https://github.com/libsdl-org/SDL/releases) | `ToyLib/External/SDL3/` |
| [SDL3_image](https://github.com/libsdl-org/SDL_image/releases) | `ToyLib/External/SDL3_image/` |
| [SDL3_ttf](https://github.com/libsdl-org/SDL_ttf/releases) | `ToyLib/External/SDL3_ttf/` |

### ビルドして起動する

```sh
cmake -S . -B build
cmake --build build --target PrepareRun
./build/GameApp
```

## 起動後の設定

ゲーム内の開発機能はランチャーの **設定 → Application → 開発機能 → 開発者モード (Developer Mode)** で切り替えます。詳しくは [Developer Mode](../reference/toylib/12-engine-developer.md) を参照してください。

既定値は [ToyLib/Settings](../../ToyLib/Settings) にあります。環境ごとの設定は起動画面の「設定」またはリポジトリの `Game/Settings/System/Application_Settings.json` で変更できます。`renderer_backend` に `GL`（OpenGL）または `VK`（Vulkan）を指定します。

実際のウィンドウサイズは **Application → 画面** で設定します。ゲーム UI の[仮想解像度](../reference/toylib/01-engine-core.md#ゲームごとの仮想解像度)は `Game/<ID>/Entry.h` で指定し、変更後に再ビルドしてください。以前の `Renderer_Settings.json` に `screen.virtual_with` と `screen.virtual_height` が残っていても読みません。独自の値を使っていたゲームでは `VirtualWidth` と `VirtualHeight` に移してください。

### ランチャーを起動せずに設定を変更する

Python 3.8 以降と Tkinter があれば、ゲームをビルドできない状態でも [Settings Editor](../../tools/Scripts/settings_editor.py) を使えます。リポジトリのルートで実行します。

```sh
python3 tools/Scripts/settings_editor.py
```

**Application** で描画 API、画面、音量、開発者モードなどを、**Renderer** で描画の詳細を、**InputConfig** でキーやゲームパッドの割り当てを変更します。各タブで **保存** を押すと、画面に表示された `Game/Settings/System` 配下のファイルに書き込みます。**デフォルトを表示** だけでは保存されません。

ビルド先の設定を直接変更する場合は、次のように `ToyLib` と `Game` がある実行ディレクトリを指定します。リソースを再コピーするとビルド先の変更が上書きされる場合があります。

```sh
python3 tools/Scripts/settings_editor.py --root build
```

## 次に進む

- 自分でルールや画面遷移を書くなら [ToyKit でゲームを作る](../toykit/README.md)
- 作りたいものを言葉で伝えてコードを生成するなら [ToyGen で作品を作る](../toygen/README.md)

## ビルドや起動でエラーが出る場合

- `glslc was not found` が出たら、shaderc（Windows・macOS）または `glslc`（Linux）がインストールされているか確認します。macOS・Linux では `glslc --version` で確認できます。
- Windows で `VCPKG_ROOT` が見つからない場合は、現在の PowerShell で `Test-Path "$env:TOYLIBGAME_VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"` が `True` になることを確認し、`cmake --preset windows -A x64` を実行します。
- 実行時にシェーダーや設定が見つからない場合は、OS 別の手順で `PrepareRun` を実行し、リポジトリのルートから起動します。シェーダーのコンパイルも必要なときは `PrepareRun` を使います。設定やアセットの再コピーだけなら `CopyRuntimeResources` ターゲットを使えます。
