# Linux でビルドする

[取得手順](README.md)を済ませ、リポジトリ直下から進めます。


## ツールとライブラリをインストールする

C++20 対応の GCC または Clang、CMake、OpenGL と Vulkan の開発ファイル、OpenAL、`glslc` を用意します。

### Debian 系（APT）

以下は Debian 13 など、SDL3 系の開発パッケージを提供している APT 環境の例です。 [Debian の SDL3 パッケージ一覧](https://packages.debian.org/search?keywords=libsdl3&searchon=sourcenames) · [Debian の glslc パッケージ](https://packages.debian.org/trixie/glslc)

```sh
sudo apt update
sudo apt install build-essential cmake libgl-dev libvulkan-dev glslc libopenal-dev
sudo apt install libsdl3-dev libsdl3-image-dev libsdl3-ttf-dev
```

### CachyOS（pacman）

```sh
sudo pacman -Syu --needed base-devel cmake libglvnd vulkan-headers vulkan-icd-loader shaderc \
  openal sdl3 sdl3_image sdl3_ttf
```

`glslc` は `shaderc` に含まれます。Vulkan で起動する場合は、GPU に対応する Vulkan ドライバーも必要です。 [shaderc のファイル一覧](https://archlinux.org/packages/extra/x86_64/shaderc/files/) · [Vulkan ドライバー一覧](https://archlinux.org/packages/extra/x86_64/vulkan-icd-loader/#pkgdeps)

### SDL3 系のパッケージがない場合

不足するライブラリのソースを下表のディレクトリに配置します。各ディレクトリの直下に `CMakeLists.txt` がある状態で構成すると、ToyLib の CMake がシステムパッケージの見つからなかったライブラリをソースからビルドします。SDL3_image と SDL3_ttf は、使用する SDL3 と互換性のあるリリースを選んでください。

| ライブラリ | ソースの配置先 |
|---|---|
| [SDL3](https://github.com/libsdl-org/SDL/releases) | `ToyLib/External/SDL3/` |
| [SDL3_image](https://github.com/libsdl-org/SDL_image/releases) | `ToyLib/External/SDL3_image/` |
| [SDL3_ttf](https://github.com/libsdl-org/SDL_ttf/releases) | `ToyLib/External/SDL3_ttf/` |

## ビルドして起動する

```sh
cmake -S . -B build
cmake --build build --target PrepareRun
./build/GameApp
```


ランチャーが開いたら [最初の作品を選択](launcher.md)。エラーが出たら [対処法](troubleshooting.md)。
