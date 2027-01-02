#include "fake_asset_loader.hpp"
#include "stub_renderer.hpp"

#include <khepri/ui/events.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <openglyph/assets/asset_cache.hpp>
#include <openglyph/assets/string_database.hpp>
#include <openglyph/ui/ui.hpp>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

using khepri::ui::MouseButton;
using khepri::ui::MouseButtonAction;
using khepri::ui::MouseButtonEvent;
using openglyph::ui::Dialog;
using openglyph::ui::DialogController;
using openglyph::ui::DialogPosition;
using openglyph::ui::UserInterface;
using ::testing::InSequence;
using ::testing::MockFunction;

namespace {

constexpr const char* DIALOGS = R"(
IDD_TEST DIALOGEX 0, 0, 400, 300
BEGIN
    PUSHBUTTON "Close", IDC_CLOSE, 0, 0, 100, 20
END
)";

constexpr const char* DIALOG_IDS = R"(
#define IDD_TEST 1
#define IDC_CLOSE 2
)";

// A button is as high as its middle texture, so it needs one to be clickable.
constexpr const char* DIALOG_STYLES = R"(
<GUIDialogs>
    <Textures File="textures">
        <Default>
            <Button_Middle>button</Button_Middle>
        </Default>
    </Textures>
</GUIDialogs>
)";

// Creates a mega texture file with a single texture.
std::string create_mega_texture(std::string_view texture_name, std::uint32_t width,
                                std::uint32_t height)
{
    constexpr std::size_t NAME_SIZE = 64;

    // The name is padded with zeroes
    std::string name(texture_name);
    name.resize(NAME_SIZE);

    std::string data;
    const auto  append_uint32 = [&](std::uint32_t value) {
        const auto bytes = std::bit_cast<std::array<char, sizeof value>>(value);
        data.append(bytes.data(), bytes.size());
    };

    append_uint32(1); // number of textures
    data.append(name);
    append_uint32(0); // x
    append_uint32(0); // y
    append_uint32(width);
    append_uint32(height);
    data.push_back('\0'); // has alpha
    return data;
}

using MockEvent = MockFunction<void()>;

// What happens to a dialog's controller.
struct MockDialogEvents
{
    MockEvent activated;
    MockEvent deactivated;
    MockEvent close_returned;
    MockEvent destroyed;
};

// A controller that reports what happens to it, and closes its dialog when its button is clicked.
class RecordingDialogController final : public DialogController
{
public:
    static constexpr std::string_view RESOURCE_NAME   = "IDD_TEST";
    static constexpr DialogPosition   DIALOG_POSITION = DialogPosition::top_left;

    RecordingDialogController(Dialog& dialog_, MockDialogEvents& events)
        : DialogController(dialog_), m_events(events)
    {
        dialog().on_button("IDC_CLOSE", [this] {
            dialog().close();
            // The controller must still be able to use its own members after closing its dialog.
            m_events.close_returned.Call();
        });
    }
    ~RecordingDialogController() override
    {
        m_events.destroyed.Call();
    }

    RecordingDialogController(const RecordingDialogController&)            = delete;
    RecordingDialogController(RecordingDialogController&&)                 = delete;
    RecordingDialogController& operator=(const RecordingDialogController&) = delete;
    RecordingDialogController& operator=(RecordingDialogController&&)      = delete;

    void on_activated() override
    {
        m_events.activated.Call();
    }
    void on_deactivated() override
    {
        m_events.deactivated.Call();
    }

private:
    MockDialogEvents& m_events;
};

class DialogCloseTest : public ::testing::Test
{
protected:
    void open_dialog(MockDialogEvents& events)
    {
        m_ui.activate_dialog<RecordingDialogController>(events);
    }

    // Clicks the close button of the active dialog.
    void click_close()
    {
        for (const auto action : {MouseButtonAction::pressed, MouseButtonAction::released}) {
            m_ui.handle_event(MouseButtonEvent{{10, 10}, MouseButton::left, action, {}});
        }
    }

    // Dialogs that are still open report their destruction when the UI is destroyed, so these must
    // outlive it.
    MockDialogEvents m_first;
    MockDialogEvents m_second;
    MockEvent        m_click_handled;

    openglyph::test::FakeAssetLoader m_asset_loader{{
        {"GUIDialogs.xml", DIALOG_STYLES},
        {"GUIDialog\\GUIDialogs.rc", DIALOGS},
        {"GUIDialog\\Resource.h", DIALOG_IDS},
        {"textures.mtd", create_mega_texture("button", 1, 20)},
    }};
    openglyph::test::StubRenderer    m_renderer;
    openglyph::AssetCache            m_asset_cache{m_asset_loader, m_renderer};
    openglyph::StringDatabase        m_string_database;
    UserInterface m_ui{m_asset_loader, m_asset_cache, m_string_database, m_renderer};
};

TEST_F(DialogCloseTest, DialogOutlivesTheClickThatClosesIt)
{
    const InSequence sequence;
    EXPECT_CALL(m_first.activated, Call());
    EXPECT_CALL(m_first.deactivated, Call());
    EXPECT_CALL(m_first.close_returned, Call());
    EXPECT_CALL(m_first.destroyed, Call());
    EXPECT_CALL(m_click_handled, Call());

    open_dialog(m_first);
    click_close();
    m_click_handled.Call();
    EXPECT_FALSE(m_ui.has_active_dialogs());
}

TEST_F(DialogCloseTest, ClosingTheTopDialogActivatesTheOneBelow)
{
    const InSequence sequence;
    EXPECT_CALL(m_first.activated, Call());
    EXPECT_CALL(m_first.deactivated, Call());
    EXPECT_CALL(m_second.activated, Call());
    EXPECT_CALL(m_second.deactivated, Call());
    EXPECT_CALL(m_first.activated, Call());
    EXPECT_CALL(m_second.close_returned, Call());
    EXPECT_CALL(m_second.destroyed, Call());
    EXPECT_CALL(m_click_handled, Call());
    EXPECT_CALL(m_first.deactivated, Call());
    EXPECT_CALL(m_first.close_returned, Call());
    EXPECT_CALL(m_first.destroyed, Call());

    open_dialog(m_first);
    open_dialog(m_second);
    click_close();
    m_click_handled.Call();
    EXPECT_TRUE(m_ui.has_active_dialogs());

    // The dialog below must receive input again
    click_close();
    EXPECT_FALSE(m_ui.has_active_dialogs());
}

} // namespace
