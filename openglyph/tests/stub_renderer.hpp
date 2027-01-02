#pragma once

#include <khepri/renderer/renderer.hpp>

#include <filesystem>
#include <memory>
#include <optional>
#include <span>

namespace openglyph::test {

// A renderer that creates nothing and draws nothing.
class StubRenderer final : public khepri::renderer::Renderer
{
public:
    [[nodiscard]] khepri::Size render_size() const noexcept override
    {
        // The size of the UI canvas, so that mouse positions are not scaled
        return {1024, 768};
    }
    [[nodiscard]] khepri::Connection
    add_render_size_listener(const khepri::Slot<void(const khepri::Size&)>& /*listener*/) override
    {
        return {};
    }
    std::unique_ptr<khepri::renderer::Shader> create_shader(const std::filesystem::path& /*path*/,
                                                            const ShaderLoader& /*loader*/) override
    {
        return {};
    }
    std::unique_ptr<khepri::renderer::Material>
    create_material(const khepri::renderer::MaterialDesc& /*material_desc*/) override
    {
        return {};
    }
    std::unique_ptr<khepri::renderer::Texture>
    create_texture(const khepri::renderer::TextureDesc& /*texture_desc*/) override
    {
        return {};
    }
    std::unique_ptr<khepri::renderer::Mesh>
    create_mesh(const khepri::renderer::MeshDesc& /*mesh_desc*/) override
    {
        return {};
    }
    std::unique_ptr<khepri::renderer::RenderPipeline>
    create_render_pipeline(const khepri::renderer::RenderPipelineDesc& /*desc*/) override
    {
        return {};
    }
    void set_dynamic_lights(const khepri::renderer::DynamicLightDesc& /*light_desc*/) override {}
    void clear(ClearFlags /*flags*/) override {}
    void present() override {}
    void render_meshes(const khepri::renderer::RenderPipeline& /*render_pipeline*/,
                       std::span<const khepri::renderer::MeshInstance> /*meshes*/,
                       const khepri::renderer::Camera& /*camera*/) override
    {
    }
    void render_sprites(const khepri::renderer::RenderPipeline& /*render_pipeline*/,
                        std::span<const khepri::renderer::Sprite> /*sprites*/,
                        const khepri::renderer::Material& /*material*/,
                        std::span<const khepri::renderer::Material::Param> /*params*/,
                        std::optional<khepri::Rect> /*scissor_rect*/) override
    {
    }
};

} // namespace openglyph::test
