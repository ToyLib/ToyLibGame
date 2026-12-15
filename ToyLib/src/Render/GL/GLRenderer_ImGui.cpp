#include "Render/GL/GLRenderer.h"
#include <imgui.h>
#include <imgui_impl_opengl3.h>

namespace toy {

// ImGui の OpenGL バックエンドが生成するシェーダーには GLSL 4.10 を指定する。
bool GLRenderer::InitImGui()
{
    return ImGui_ImplOpenGL3_Init("#version 410 core");
}

void GLRenderer::BeginImGuiFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
}

void GLRenderer::DrawImGui()
{
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void GLRenderer::ShutdownImGui()
{
    ImGui_ImplOpenGL3_Shutdown();
}

} // namespace toy
