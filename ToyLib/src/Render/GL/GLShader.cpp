#include "Render/GL/GLShader.h"
#include "Render/GL/GLBindingPoints.h"

#include <cstring>
#include <filesystem>

namespace toy {

// 同値スキップ用
GLuint GLShader::sCurrentShaderID = 0;

//=============================================================
// シェーダープログラム読み込み／セットアップ
//=============================================================

// シェーダー読み込み
//  - 頂点シェーダー／フラグメントシェーダーをコンパイルしてリンクする
//  - 成功すると mShaderProgramID が有効なプログラムになる
bool GLShader::Load(const std::string& vertName, const std::string& fragName)
{
    // 頂点シェーダーコンパイル
    if (!CompileShader(vertName, GL_VERTEX_SHADER, mVertexShaderID))
    {
        return false;
    }
    
    // フラグメントシェーダーコンパイル
    if (!CompileShader(fragName, GL_FRAGMENT_SHADER, mFragShaderID))
    {
        return false;
    }
    
    // シェーダープログラム作成＆リンク
    mShaderProgramID = glCreateProgram();
    glAttachShader(mShaderProgramID, mVertexShaderID);
    glAttachShader(mShaderProgramID, mFragShaderID);
    glLinkProgram(mShaderProgramID);

    // リンクエラーがないかチェック
    if (!IsValidProgram())
    {
        return false;
    }

    // UBO binding ポイントを設定
    // BonePalette / SceneUBO / ShadowSceneUBO ブロックが存在するシェーダに対して有効。
    // GL 4.1 は layout(binding=N) が使えないため C++ 側で設定する。
    // Vulkan 側は GLSL で layout(set=0, binding=N) を直接指定するので不要。
    BindUniformBlock("BonePalette",    toy::gl::kBonePaletteBinding);
    BindUniformBlock("SceneUBO",       toy::gl::kSceneUBOBinding);
    BindUniformBlock("ShadowSceneUBO", toy::gl::kShadowUBOBinding);

    return true;
}

bool GLShader::LoadWithTransformFeedback(
    const std::string& vertName,
    const std::string& fragName,
    const std::vector<const char*>& varyings,
    GLenum bufferMode)
{
    // vertex
    if (!CompileShader(vertName, GL_VERTEX_SHADER, mVertexShaderID))
    {
        return false;
    }
    // 更新用プログラムは頂点シェーダーだけで動作するため、フラグメントシェーダーは省略できる。
    bool hasFrag = !fragName.empty();
    if (hasFrag)
    {
        if (!CompileShader(fragName, GL_FRAGMENT_SHADER, mFragShaderID))
        {
            return false;
        }
    }
    else
    {
        mFragShaderID = 0;
    }

    mShaderProgramID = glCreateProgram();
    glAttachShader(mShaderProgramID, mVertexShaderID);
    if (hasFrag)
    {
        glAttachShader(mShaderProgramID, mFragShaderID);
    }
    
    // Transform Feedback で取得する出力変数はプログラムのリンク前に指定する。
    if (!varyings.empty())
    {
        glTransformFeedbackVaryings(
            mShaderProgramID,
            (GLsizei)varyings.size(),
            varyings.data(),
            bufferMode
        );
    }

    glLinkProgram(mShaderProgramID);

    if (!IsValidProgram())
    {
        return false;
    }

    BindUniformBlock("BonePalette",    toy::gl::kBonePaletteBinding);
    BindUniformBlock("SceneUBO",       toy::gl::kSceneUBOBinding);
    BindUniformBlock("ShadowSceneUBO", toy::gl::kShadowUBOBinding);

    return true;
}

// GL リソース解放
void GLShader::Unload()
{
    // 次に作るコンテキストで同じ ID が使われるので、記録を残さない
    if (sCurrentShaderID == mShaderProgramID)
    {
        glUseProgram(0);
        sCurrentShaderID = 0;
    }

    glDeleteProgram(mShaderProgramID);
    glDeleteShader(mVertexShaderID);
    glDeleteShader(mFragShaderID);
}

// このシェーダープログラムを OpenGL にバインド
void GLShader::SetActive()
{
    if (sCurrentShaderID == mShaderProgramID)
    {
        return;
    }
    glUseProgram(mShaderProgramID);
    sCurrentShaderID = mShaderProgramID;
}


//=============================================================
// Uniform セット系
//=============================================================

// 4x4 行列を uniform に送る
void GLShader::SetMatrixUniform(const char* name, const Matrix4& matrix)
{
    GLint loc = glGetUniformLocation(mShaderProgramID, name);
    glUniformMatrix4fv(loc, 1, GL_TRUE, matrix.GetAsFloatPtr());
}

// uViewProj 専用: Sprite/UnlitQuad はパス内で同一の行列を毎描画送っているため、
// 前回値と同じならバイト比較でスキップする（同一シェーダに対する呼び出しのみ有効）
void GLShader::SetViewProjUniformIfChanged(const Matrix4& matrix)
{
    if (mHasLastViewProj && std::memcmp(&mLastViewProj, &matrix, sizeof(Matrix4)) == 0)
    {
        return;
    }

    SetMatrixUniform("uViewProj", matrix);
    mLastViewProj = matrix;
    mHasLastViewProj = true;
}

// 4x4 行列配列を uniform に送る（スキンメッシュのボーン行列など）
void GLShader::SetMatrixUniforms(const char* name, const Matrix4* matrices, unsigned count)
{
    GLint loc = glGetUniformLocation(mShaderProgramID, name);
    glUniformMatrix4fv(loc, count, GL_TRUE, matrices[0].GetAsFloatPtr());
}

// vec3 を uniform に送る
void GLShader::SetVectorUniform(const char* name, const Vector3& vector)
{
    GLint loc = glGetUniformLocation(mShaderProgramID, name);
    glUniform3fv(loc, 1, vector.GetAsFloatPtr());
}

// vec2 を uniform に送る
void GLShader::SetVector2Uniform(const char* name, const Vector2& vector)
{
    GLint loc = glGetUniformLocation(mShaderProgramID, name);
    glUniform2fv(loc, 1, vector.GetAsFloatPtr());
}

// vec4 を uniform に送る
void GLShader::SetVector4Uniform(const char* name, float x, float y, float z, float w)
{
    GLint loc = glGetUniformLocation(mShaderProgramID, name);
    glUniform4f(loc, x, y, z, w);
}

// float を uniform に送る
void GLShader::SetFloatUniform(const char* name, float value)
{
    GLint loc = glGetUniformLocation(mShaderProgramID, name);
    glUniform1f(loc, value);
}

// bool を uniform に送る（内部的には int として送る）
void GLShader::SetBooleanUniform(const char *name, bool value)
{
    GLint loc = glGetUniformLocation(mShaderProgramID, name);
    glUniform1i(loc, value);
}

// sampler 用のテクスチャユニット番号を送る
void GLShader::SetTextureUniform(const char* name, GLuint textureUnit)
{
    GLint loc = glGetUniformLocation(mShaderProgramID, name);
    glUniform1i(loc, textureUnit);
}

// int を uniform に送る
void GLShader::SetIntUniform(const char* name, int value)
{
    GLint loc = glGetUniformLocation(mShaderProgramID, name);
    glUniform1i(loc, value);
}


//=============================================================
// シェーダーコンパイル／リンクエラー確認
//=============================================================

// シェーダーファイルを読み込んでコンパイル
//  - fileName  : GLSL ファイルパス
//  - shaderType: GL_VERTEX_SHADER / GL_FRAGMENT_SHADER など
//  - outShader : コンパイル済みシェーダー ID を返す
bool GLShader::CompileShader(const std::string& fileName, GLenum shaderType, GLuint& outShader)
{
    std::ifstream shaderFile(fileName);
    if (shaderFile.is_open())
    {
        // GLSL 4.10 では隣接する共通ファイルを一段だけ展開する。
        std::stringstream source;
        std::string line;
        while (std::getline(shaderFile, line))
        {
            if (line.compare(0, 10, "#include \"") != 0)
            {
                source << line << '\n';
                continue;
            }
            const auto end = line.find('"', 10);
            if (end == std::string::npos)
            {
                return false;
            }
            const std::filesystem::path name(line.substr(10, end - 10));
            if (name.has_parent_path())
            {
                return false;
            }
            const auto path = std::filesystem::path(fileName).parent_path() / name;
            std::ifstream include(path);
            if (!include)
            {
                std::cerr << "Missing GLSL include: " << path << std::endl;
                return false;
            }
            source << include.rdbuf() << '\n';
        }
        const auto contents = source.str();
        const char* contentsChar = contents.c_str();
        
        // シェーダー作成＆コンパイル
        outShader = glCreateShader(shaderType);
        glShaderSource(outShader, 1, &(contentsChar), nullptr);
        glCompileShader(outShader);
        
        // コンパイル結果チェック
        if (!IsCompiled(outShader))
        {
            std::cerr << "Failed to compile shader: "
                      << fileName.c_str() << std::endl;
            return false;
        }
    }
    else
    {
        std::cerr << "Shader file not found: "
                  << fileName.c_str() << std::endl;
        return false;
    }
    
    return true;
}

// シェーダーコンパイル結果チェック
bool GLShader::IsCompiled(GLuint shader)
{
    GLint status;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    
    if (status != GL_TRUE)
    {
        char buffer[512];
        memset(buffer, 0, 512);
        glGetShaderInfoLog(shader, 511, nullptr, buffer);
        std::cerr << "GLSL Compile Failed: "
                  << buffer << std::endl;
        return false;
    }
    
    return true;
}

// プログラムリンク結果チェック
bool GLShader::IsValidProgram()
{
    GLint status;
    glGetProgramiv(mShaderProgramID, GL_LINK_STATUS, &status);
    if (status != GL_TRUE)
    {
        char buffer[512];
        memset(buffer, 0, 512);
        glGetProgramInfoLog(mShaderProgramID, 511, nullptr, buffer);
        std::cerr << "GLSL Link Failed: "
                  << buffer << std::endl;
        return false;
    }
    
    return true;
}

// UBO binding ポイントをプログラムに設定する
//   ブロック名が存在しない場合は何もしない（非スキンシェーダでも安全に呼べる）
void GLShader::BindUniformBlock(const char* blockName, GLuint bindingPoint)
{
    GLuint idx = glGetUniformBlockIndex(mShaderProgramID, blockName);
    if (idx != GL_INVALID_INDEX)
    {
        glUniformBlockBinding(mShaderProgramID, idx, bindingPoint);
    }
}

} // namespace toy
