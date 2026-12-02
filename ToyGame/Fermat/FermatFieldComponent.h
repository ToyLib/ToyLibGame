#pragma once

#include "Math/FermatMath.h"
#include "Graphics/Effect/WireframeComponent.h"
#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

namespace fermat {

// 背景の格子線、理論上の曲面、表示範囲内の整数格子点を描く。
class FermatFieldComponent final : public toy::WireframeComponent
{
public:
    // 曲面に近い点、完全一致点のみ、表示範囲内の全点の3モード。
    enum class LatticeMode { NearSurface, Exact, All };

    explicit FermatFieldComponent(toy::Actor* owner);
    void SetExponent(unsigned exponent);
    void SetLatticeMode(LatticeMode mode);
    void SetPresentation(float morph, float latticeOpacity, float exactOpacity);
    void CycleLatticeMode();
    void ToggleGrid() { mShowGrid = !mShowGrid; }
    void ToggleSurface() { mShowSurface = !mShowSurface; }
    unsigned GetExponent() const { return mExponent; }
    LatticeMode GetLatticeMode() const { return mMode; }
    std::size_t GetExactCount() const { return mExactCount; }
    std::string_view GetLatticeModeName() const;
    void GatherRenderItems(toy::RenderQueue& queue) override;

private:
    struct LatticeBatch
    {
        std::shared_ptr<toy::VertexArray> geometry;
        Vector3 color;
        float opacity;
    };

    struct SurfaceMeshes
    {
        std::shared_ptr<toy::VertexArray> fill;
        std::shared_ptr<toy::VertexArray> wire;
    };

    // 10秒間の曲面変形を300段階に分け、必要になった段階のメッシュを保存する。
    static constexpr unsigned MorphSteps = 300;
    static SurfaceMeshes BuildSurface(double exponent, unsigned subdivisions);
    void BuildLattice(bool allPoints);

    unsigned mExponent = math::MinExponent;
    std::size_t mExactCount = 0;
    bool mShowGrid = true;
    bool mShowSurface = true;
    LatticeMode mMode = LatticeMode::NearSurface;
    std::vector<LatticeBatch> mNearBatches;
    std::vector<LatticeBatch> mAllBatches;
    std::shared_ptr<toy::VertexArray> mExact;
    SurfaceMeshes mSurface;
    std::array<SurfaceMeshes, MorphSteps + 1> mMorphSurfaces;
    unsigned mMorphStep = 0;
    float mLatticeOpacity = 1.0f;
    float mExactOpacity = 1.0f;
};

} // namespace fermat
