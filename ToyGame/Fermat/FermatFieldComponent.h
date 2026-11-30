#pragma once

#include "Math/FermatMath.h"
#include "Graphics/VisualComponent.h"
#include <cstddef>
#include <string_view>
#include <vector>

namespace fermat {

class FermatFieldComponent final : public toy::VisualComponent
{
public:
    enum class LatticeMode { NearSurface, Exact, All };

    explicit FermatFieldComponent(toy::Actor* owner);
    void SetExponent(unsigned exponent);
    void SetLatticeMode(LatticeMode mode);
    void CycleLatticeMode();
    void ToggleGrid() { mShowGrid = !mShowGrid; }
    void ToggleSurface() { mShowSurface = !mShowSurface; }
    unsigned GetExponent() const { return mExponent; }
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

    void BuildSurface();
    void BuildLattice(bool allPoints);

    unsigned mExponent = math::MinExponent;
    std::size_t mExactCount = 0;
    bool mShowGrid = true;
    bool mShowSurface = true;
    LatticeMode mMode = LatticeMode::NearSurface;
    std::vector<LatticeBatch> mNearBatches;
    std::vector<LatticeBatch> mAllBatches;
    std::shared_ptr<toy::VertexArray> mExact;
    std::shared_ptr<toy::VertexArray> mSurface;
    std::shared_ptr<toy::VertexArray> mSurfaceWire;
    std::shared_ptr<toy::VertexArray> mGrid;
};

} // namespace fermat
