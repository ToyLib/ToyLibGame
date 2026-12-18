#include "Entry.h"
#include "ToyKit.h"
#include "ToyLib.h"
#include "Asset/Geometry/VertexArray.h"
#include "Graphics/Mesh/UnlitMeshComponent.h"
#include "Graphics/Effect/ParticleComponent.h"
#include "Graphics/Mesh/SkeletalMeshComponent.h"
#include "Graphics/Sprite/SpriteComponent.h"
#include "Render/LightingManager.h"
#include "Render/RenderQueue.h"
#include "Asset/Geometry/Mesh.h"
#include <type_traits>
#include <array>
#include <cmath>
#include <ctime>

namespace game_entry::CoolClock {
using namespace toy;
using namespace toy::kit;

// wolf.glb の Wolf_Fur だけを半透明にし、胴体は通常の不透明描画に残す。
class WolfMesh final : public SkeletalMeshComponent
{
public:
    using SkeletalMeshComponent::SkeletalMeshComponent;

    void GatherRenderItems(RenderQueue& queue) override
    {
        const auto first = queue.Items().size();
        SkeletalMeshComponent::GatherRenderItems(queue);
        if (!GetMesh()) return;
        const auto fur = GetMesh()->GetMaterial(4);
        for (auto i = first; i < queue.Items().size(); ++i)
        {
            auto& item = queue.Items()[i];
            if (!fur || item.material.ptr != fur.get()) continue;
            auto payload = queue.GetSkinnedMeshPayload(item.payloadIndex);
            payload.opacity = .45f;
            item.payloadIndex = queue.PushSkinnedMeshPayload(payload);
            item.blend = BlendMode::Alpha;
        }
    }
};

class ClockScene final : public IScene
{
public:
    static constexpr auto SceneID = "Clock";
    const char* GetSceneID() const override { return SceneID; }

private:
    Actor *hour{}, *minute{}, *second{}, *cat{};
    SkeletalMeshComponent* runner{};
    UnlitMeshComponent* forest{};
    std::array<SpriteComponent*, 18> digits{};
    ParticleComponent* smoke{};
    Vector3 start, end;
    float runTime = 10.f;
    int period = -1;
    std::time_t lastTick = -1;

    // 元の垂直画角70度に合わせ、共通の投影設定を変えずに奥行きを補正する。
    Vector3 Project(Vector3 point)
    {
        const float fov = GetApp()->GetRenderer()->GetPerspectiveFov();
        point.z *= std::tan(Math::ToRadians(35.f)) / std::tan(Math::ToRadians(fov * .5f));
        return point;
    }

    template<class T = MeshComponent>
    Actor* Model(const char* file, Vector3 position, float scale)
    {
        auto* actor = CreateActor<Actor>();
        actor->SetPosition(Project(position));
        actor->SetScale(scale);
        auto* mesh = actor->CreateComponent<T>();
        mesh->SetMesh(GetApp()->GetAssetManager()->GetMesh(file));
        if constexpr (std::is_base_of_v<SkeletalMeshComponent, T>) mesh->SetAnimID(0, true);
        return actor;
    }

    void ValidateLayout(const SceneDesc& scene, SceneDiagnostics& report) const override
    {
        for (const auto* id : {"Dial", "Wolf", "CatStart", "CatEnd"})
            if (!scene.Markers().Find(id)) report.BlockLayout(id, "missing clock marker");
    }

    void OnLayoutLoaded() override
    {
        for (const auto* id : {"Dial", "Wolf", "CatStart", "CatEnd"})
            if (!FindMarker(id)) return;
        UseFixedCamera(Vector3::Zero, Vector3(0, 0, -1));
        const auto center = FindMarker("Dial")->position;
        Model("dial.glb", center, .005f)->SetRotation(Quaternion(Vector3::UnitY, Math::Pi));
        hour = Model("hour.glb", center + Vector3(0,0,3), .08f);
        minute = Model("min.glb", center + Vector3(0,0,5), .1f);
        second = Model("sec.glb", center + Vector3(0,0,7), .1f);
        Model<WolfMesh>("ToyKit/Models/Animals/wolf.glb", FindMarker("Wolf")->position, 1);
        start = FindMarker("CatStart")->position;
        end = FindMarker("CatEnd")->position;
        cat = Model<SkeletalMeshComponent>("ToyKit/Models/Animals/cat.glb", start, 1);
        cat->SetRotation(Quaternion(Vector3::UnitY, Math::ToRadians(-3.f)));
        runner = cat->GetComponent<SkeletalMeshComponent>();
        runner->SetVisible(false);

        auto* emitter = CreateActor<Actor>();
        emitter->SetPosition(Project(start + Vector3(0, 0, 100)));
        smoke = emitter->CreateComponent<ParticleComponent>();
        smoke->SetTexture(GetApp()->GetAssetManager()->GetTexture("smoke.jpg"));
        smoke->Init({.mode = ParticleMode::Smoke, .maxParticles = 5,
                     .componentLife = .8f, .particleLife = 1.f, .size = 200.f,
                     .spawnRatePerSec = 60.f, .spread = 80.f, .lift = 15.f,
                     .additiveBlend = true, .warmStart = false, .studio = true});
        smoke->Stop();

        // カメラは -Z 方向を向くので画面右が -X。
        const float h = 700 * std::tan(Math::ToRadians(35.f));
        const float w = h * 16 / 9;
        const float vertices[] = {
            w,h,0, 0,0,1, 0,0,  -w,h,0, 0,0,1, 1,0,
            w,-h,0, 0,0,1, 0,1, -w,-h,0, 0,0,1, 1,1
        };
        const unsigned indices[] = {0,1,2, 2,1,3};
        auto* plane = CreateActor<Actor>();
        plane->SetPosition(Project(Vector3{0,0,-700}));
        // 毛の透明部分に森が映るよう、半透明モデルより先に描く。
        forest = plane->CreateComponent<UnlitMeshComponent>(0);
        forest->SetVertexArray(std::make_shared<VertexArray>(vertices,4,indices,6));
    }

    void DefineUI() override
    {
        auto* hud = CreateActor<Actor>();
        for (int i = 0; i < digits.size(); ++i)
        {
            auto* glyph = digits[i] = hud->CreateComponent<SpriteComponent>();
            glyph->SetIsTopLeft(false);
            if (i < 8) glyph->SetOffset(Vector3{720.f + i * 64, 624, 0});
            else
            {
                glyph->SetScale(.4f, .4f);
                glyph->SetOffset(Vector3{890.f + (i - 7) * 25.6f, 540, 0});
            }
        }
        Update(0);
    }

    void SetPeriod(int h)
    {
        const int index = h < 5 || h >= 20 ? 3 : h < 11 ? 0 : h < 16 ? 1 : 2;
        if (period == index) return;
        period = index;
        const Vector3 ambient[] = {Vector3{.3f,.3f,.3f},Vector3{1,1,1},Vector3{.6f,.6f,.5f},Vector3{.72f,.72f,.82f}};
        const Vector3 diffuse[] = {Vector3{.8f,.8f,.8f},Vector3{1,1,1},Vector3{.6f,.3f,.1f},Vector3{.35f,.25f,.45f}};
        auto lights = GetApp()->GetRenderer()->GetLightingManager();
        lights->SetAmbientColor(ambient[index]);
        lights->SetLightDiffuseColor(diffuse[index]);
        forest->SetTexture(GetApp()->GetAssetManager()->GetTexture("bg" + std::to_string(index+1) + ".jpg"));
    }

    void Tick(const std::tm& t)
    {
        SetPeriod(t.tm_hour);
        auto turn = [](Actor* hand, float degrees) {
            hand->SetRotation(Quaternion(Vector3::UnitZ, Math::ToRadians(degrees)));
        };
        turn(hour, (t.tm_hour % 12) * 30 + t.tm_min * .5f);
        turn(minute, t.tm_min * 6);
        turn(second, t.tm_sec * 6);
        char text[19];
        if (std::strftime(text, sizeof text, "%H:%M.%S%Y/%m/%d", &t) == digits.size())
        {
            for (size_t i = 0; i < digits.size(); ++i)
            {
                const char c = text[i];
                const std::string name = c == ':' ? "colon" : c == '.' ? "dot" :
                                         c == '/' ? "slash" : std::string(1,c);
                digits[i]->SetTexture(GetApp()->GetAssetManager()->GetTexture("num/" + name + ".png"));
            }
        }
        if (t.tm_sec == 0)
        {
            runTime = 0;
            smoke->Reset();
            smoke->Start();
        }
    }

    void Update(float dt) override
    {
        if (!forest) return;
        const auto now = std::time(nullptr);
        if (now != lastTick)
        {
            if (const auto* time = std::localtime(&now)) Tick(*time);
            lastTick = now;
        }
        if (runTime >= 10) return;
        runTime += dt;
        runner->SetVisible(runTime < 10);
        cat->SetPosition(Project(start + (end-start) * (runTime / 10)));
    }
};

std::string Application::ConfigureGame(GameFlow& flow)
{
    flow.RegisterScene<ClockScene>();
    return ClockScene::SceneID;
}
} // namespace game_entry::CoolClock
