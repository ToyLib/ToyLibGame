#pragma once
#include <unordered_map>
#include <memory>
#include <filesystem>
#include <string>
#include <cstdint>

namespace toy {

//=====================================================================
// AssetManager
//
// ゲーム内で共有するアセットの読み込みとキャッシュを管理する。
//  - テクスチャ、メッシュ、サウンド、音楽、フォント をキャッシュ管理
//  - 同じファイルを複数回読み込まない（メモリ効率）
//  - Embedded Texture（FBX/GLTF の埋め込み画像）にも対応
//
// ※ ゲーム開始時に Application がインスタンスを保持し、
//    各 Actor / Component は必要に応じて AssetManager 経由で読み込む。
//=====================================================================
class AssetManager
{
public:
    AssetManager();
    virtual ~AssetManager();

    //=========================================================
    // メッシュ（FBX/GLTF/OBJなど）取得
    //  - キャッシュされたものがあれば再利用
    //  - isRightHanded : 右手座標系モデル対応
    //=========================================================
    std::shared_ptr<class Mesh> GetMesh(const std::string& fileName,
                                        bool isRightHanded = false);

    //=========================================================
    // テクスチャ取得（PNG, JPG, DDS など）
    //=========================================================
    std::shared_ptr<class Texture> GetTexture(const std::string& fileName);

    //=========================================================
    // Embedded Texture 取得（aiTexture や GLB 内の画像データ）
    // nameKey : 識別用キー（"_EMBED_0" など）
    //=========================================================
    std::shared_ptr<class Texture> GetEmbeddedTexture(const std::string& nameKey,
                                                      const uint8_t* data,
                                                      size_t dataSize);
    //=========================================================
    // 白 1x1 テクスチャ生成
    // 識別キー不要
    //=========================================================
    std::shared_ptr<class Texture> GetWhite1x1Texture();
    // 足元影用の黒い円。中心から外側へ透明になる。
    std::shared_ptr<class Texture> GetSoftShadowTexture();

    //=========================================================
    // 角丸矩形テクスチャ生成（白、アンチエイリアス付き）
    //  - UI の 9-slice 用。色は描画側（Tint）で付ける
    //  - lineWidth == 0 : 塗りつぶし
    //    lineWidth >  0 : 枠線のみ（太さ lineWidth px）
    //  - サイズは (radius * 2 + 4) 四方。9-slice の角は radius px
    //=========================================================
    std::shared_ptr<class Texture> GetRoundedRectTexture(int radius, int lineWidth = 0);

    //=========================================================
    // 効果音（SE）
    //=========================================================
    std::shared_ptr<class SoundEffect> GetSoundEffect(const std::string& fileName);

    //=========================================================
    // BGM（Music）
    //=========================================================
    std::shared_ptr<class Music> GetMusic(const std::string& fileName);

    //=========================================================
    // フォント（TextFont）
    //=========================================================
    std::shared_ptr<class TextFont> GetFont(const std::string& fileName,
                                            int pointSize);

    // 先頭のディレクトリ名でマウントを選ぶ。未登録ならデフォルトを使用する。
    void Mount(const std::filesystem::path& root) { Mount("", root); }
    // マウント直下の論理ディレクトリ名を、任意の相対ディレクトリへ対応付ける。
    using Directories = std::unordered_map<std::string, std::filesystem::path>;
    struct MountPoint
    {
        std::filesystem::path root;
        Directories directories;
        std::filesystem::path Resolve(const std::filesystem::path& relative) const;
    };
    void Mount(const std::string& name, const std::filesystem::path& root, Directories directories = {});
    void Unmount(const std::string& name);
    std::filesystem::path ResolvePath(const std::filesystem::path& path) const;
    std::string GetAssetsPath() const { return mRoots.at("").root.string(); }

    // 空文字はデフォルトのみ。引数なしは全マウントのキャッシュを解放する。
    void UnloadData(const std::string& name);
    void UnloadData();

private:
    //===========================
    // キャッシュ管理マップ群
    //===========================
    std::unordered_map<std::string, std::shared_ptr<class Texture>>     mTextures;
    std::unordered_map<std::string, std::shared_ptr<class Mesh>>        mMeshes;
    std::unordered_map<std::string, std::shared_ptr<class SoundEffect>> mSoundEffects;
    std::unordered_map<std::string, std::shared_ptr<class Music>>       mMusics;
    std::unordered_map<std::string, std::shared_ptr<class TextFont>>    mTextFonts;

    std::unordered_map<std::string, MountPoint> mRoots {{"", {"Game/Assets", {}}}};

};

} // namespace toy
