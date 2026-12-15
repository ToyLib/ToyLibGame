#pragma once

#include "Utils/MathUtil.h"
#include <memory>

namespace toy {

//==============================================================================
// SceneCaptureRequest
//  - Draw() 前に積んでおき、RenderTarget へ描画する要求
//==============================================================================
struct SceneCaptureRequest
{
    std::shared_ptr<class IRenderTarget> rt;

    Matrix4 view { Matrix4::Identity };
    Matrix4 proj { Matrix4::Identity };

    bool drawUI { false };

    // キャプチャ対象の選択。drawUI と drawOverlay は予約項目。
    bool drawSky     { true };
    bool drawWorld   { true };
    bool drawOverlay { false };
};

} // namespace toy
