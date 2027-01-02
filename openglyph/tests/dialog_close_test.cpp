#include <khepri/renderer/renderer.hpp>
#include <khepri/ui/button.hpp>
#include <khepri/ui/events.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <openglyph/assets/asset_cache.hpp>
#include <openglyph/assets/asset_loader.hpp>
#include <openglyph/assets/string_database.hpp>
#include <openglyph/ui/ui.hpp>

#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using khepri::ui::MouseButton;
using khepri::ui::MouseButtonAction;
using khepri::ui::MouseButtonEvent;
using openglyph::ui::Dialog;
using openglyph::ui::DialogController;
using openglyph::ui::DialogPosition;
using openglyph::ui::UserInterface;
using ::testing::ElementsAre;

namespace {

// A renderer that creates nothing and draws nothing.
class StubRenderer final : public khepri::renderer::Renderer
{
public:
    [[nodiscard]] khepri::Size render_size() const noexcept override
    {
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

class RecordingController;

// What the controllers in a test report about themselves.
struct Record
{
    std::vector<std::string> log;
    RecordingController*     active{nullptr};
};

// A controller that records what happens to it.
class RecordingController final : public DialogController
{
public:
    static constexpr std::string_view RESOURCE_NAME   = "IDD_TEST";
    static constexpr DialogPosition   DIALOG_POSITION = DialogPosition::top_left;

    RecordingController(Dialog& dialog, std::string name, Record& record)
        : DialogController(dialog), m_name(std::move(name)), m_record(record)
    {
    }
    ~RecordingController() override
    {
        m_record.log.push_back(m_name + ":destroyed");
    }

    RecordingController(const RecordingController&)            = delete;
    RecordingController(RecordingController&&)                 = delete;
    RecordingController& operator=(const RecordingController&) = delete;
    RecordingController& operator=(RecordingController&&)      = delete;

    void on_activated() override
    {
        m_record.active = this;
        m_record.log.push_back(m_name + ":activated");
    }
    void on_deactivated() override
    {
        m_record.log.push_back(m_name + ":deactivated");
    }

    void close()
    {
        dialog().close();
        // The controller must still be able to use its own members after closing its dialog.
        m_record.log.push_back(m_name + ":close returned");
    }

private:
    std::string m_name;
    Record&     m_record;
};

class DialogCloseTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // Tests can run in parallel, so each test run gets its own directory.
        m_data_path = std::filesystem::path(::testing::TempDir()) /
                      ("dialog_close_" + std::to_string(std::random_device{}()));
        write_resource("GUIDialog\\GUIDialogs.rc",
                       "IDD_TEST DIALOGEX 0, 0, 400, 300\nBEGIN\nEND\n");
        write_resource("GUIDialog\\Resource.h", "#define IDD_TEST 1\n");

        m_asset_loader.emplace(std::vector<std::filesystem::path>{m_data_path});
        m_asset_cache.emplace(*m_asset_loader, m_renderer);
        m_ui.emplace(*m_asset_loader, *m_asset_cache, m_string_database, m_renderer);
    }

    void TearDown() override
    {
        m_ui.reset();
        std::filesystem::remove_all(m_data_path);
    }

    void open_dialog(const std::string& name)
    {
        m_ui->activate_dialog<RecordingController>(name, m_record);
    }

    // Clicks a button that closes the active dialog.
    void click_close()
    {
        const auto button = std::make_shared<khepri::ui::Button>(khepri::ui::Layout::fill());
        button->add_click_listener([this] { m_record.active->close(); });
        m_ui->canvas().add(button);

        // The button fills the canvas, so any position hits it.
        for (const auto action : {MouseButtonAction::pressed, MouseButtonAction::released}) {
            m_ui->handle_event(MouseButtonEvent{{10, 10}, MouseButton::left, action, {}});
        }
    }

    Record                                m_record;
    StubRenderer                          m_renderer;
    openglyph::StringDatabase             m_string_database;
    std::optional<openglyph::AssetLoader> m_asset_loader;
    std::optional<openglyph::AssetCache>  m_asset_cache;
    std::optional<UserInterface>          m_ui;

private:
    void write_resource(std::string_view name, std::string_view text) const
    {
        const auto path = m_data_path / "Data" / "Resources" / name;
        std::filesystem::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary) << text;
    }

    std::filesystem::path m_data_path;
};

TEST_F(DialogCloseTest, DialogOutlivesTheClickThatClosesIt)
{
    open_dialog("menu");
    m_record.log.clear();

    click_close();
    EXPECT_THAT(m_record.log,
                ElementsAre("menu:deactivated", "menu:close returned", "menu:destroyed"));
    EXPECT_FALSE(m_ui->has_active_dialogs());
}

TEST_F(DialogCloseTest, ClosingTheTopDialogActivatesTheOneBelow)
{
    open_dialog("lower");
    open_dialog("upper");
    m_record.log.clear();

    click_close();
    EXPECT_THAT(m_record.log, ElementsAre("upper:deactivated", "lower:activated",
                                          "upper:close returned", "upper:destroyed"));
    EXPECT_TRUE(m_ui->has_active_dialogs());
}

} // namespace
