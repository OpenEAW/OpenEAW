#include "test_widget.hpp"

#include <khepri/ui/button.hpp>
#include <khepri/ui/canvas.hpp>
#include <khepri/ui/events.hpp>
#include <khepri/ui/layout.hpp>
#include <khepri/ui/renderer.hpp>

#include <gtest/gtest.h>

#include <memory>

using khepri::test::StubRenderer;
using khepri::ui::Button;
using khepri::ui::Canvas;
using khepri::ui::Layout;
using khepri::ui::MouseButton;
using khepri::ui::MouseButtonAction;
using khepri::ui::MouseButtonEvent;
using khepri::ui::MouseMoveEvent;
using khepri::ui::Renderer;

namespace {

// Label style materials used by ButtonTest, distinguished by button state.
constexpr Renderer::MaterialId kEnabledMaterial   = 0;
constexpr Renderer::MaterialId kMouseOverMaterial = 1;
constexpr Renderer::MaterialId kPressedMaterial   = 2;
constexpr Renderer::MaterialId kDisabledMaterial  = 3;

class ButtonTest : public ::testing::Test
{
protected:
    ButtonTest()
    {
        Button::Style style;
        style.enabled.label_style.material   = kEnabledMaterial;
        style.disabled.label_style.material  = kDisabledMaterial;
        style.mouseover.label_style.material = kMouseOverMaterial;
        style.pressed.label_style.material   = kPressedMaterial;
        m_button->style(style);

        // add() dispatches hover at the canvas's initial cursor (0,0), so no button state changes.
        m_canvas.add(m_button);
        m_button->add_click_listener([this] { ++m_clicks; });
    }

    bool move(long x, long y)
    {
        return m_canvas.handle_event(MouseMoveEvent{{x, y}});
    }

    bool press(long x, long y, MouseButton b = MouseButton::left)
    {
        return m_canvas.handle_event(MouseButtonEvent{{x, y}, b, MouseButtonAction::pressed, {}});
    }

    bool release(long x, long y, MouseButton b = MouseButton::left)
    {
        return m_canvas.handle_event(MouseButtonEvent{{x, y}, b, MouseButtonAction::released, {}});
    }

    Renderer::MaterialId label_material()
    {
        m_canvas.render();
        // Label::render is the last render_texts call: children render after their parent.
        return m_renderer.text_materials().back();
    }

    StubRenderer            m_renderer;
    Canvas                  m_canvas{{200, 200}, m_renderer};
    std::shared_ptr<Button> m_button =
        std::make_shared<Button>(Layout::top_left({10, 10}, {60, 30}));
    int m_clicks{0};
};

TEST_F(ButtonTest, ClickInsideFiresOnce)
{
    move(30, 20);
    press(30, 20);
    release(30, 20);

    EXPECT_EQ(m_clicks, 1);
    EXPECT_FALSE(m_button->pressed());
}

TEST_F(ButtonTest, ReleaseOutsideDoesNotFire)
{
    press(30, 20);
    move(150, 150);
    release(150, 150);

    EXPECT_EQ(m_clicks, 0);
    EXPECT_FALSE(m_button->pressed());
}

TEST_F(ButtonTest, ClickOnChildFiresOnce)
{
    // (30,20) lands on the Label child; the event bubbles to the button.
    press(30, 20);
    release(30, 20);

    EXPECT_EQ(m_clicks, 1);
    EXPECT_FALSE(m_button->pressed());
}

TEST_F(ButtonTest, RightButtonDoesNotFire)
{
    move(30, 20);
    press(30, 20, MouseButton::right);
    release(30, 20, MouseButton::right);

    EXPECT_EQ(m_clicks, 0);
    EXPECT_FALSE(m_button->pressed());
}

TEST_F(ButtonTest, DisabledButtonDoesNotReceivePress)
{
    m_button->enabled(false);

    move(30, 20);
    press(30, 20);
    release(30, 20);

    EXPECT_EQ(m_clicks, 0);
    EXPECT_FALSE(m_button->pressed());
    EXPECT_EQ(label_material(), kDisabledMaterial);
}

TEST_F(ButtonTest, HoverStyleState)
{
    move(15, 15);
    EXPECT_EQ(label_material(), kMouseOverMaterial);

    // Moving within the button keeps the mouseover style.
    move(30, 20);
    EXPECT_EQ(label_material(), kMouseOverMaterial);

    press(30, 20);
    EXPECT_EQ(label_material(), kPressedMaterial);
    release(30, 20);
    EXPECT_EQ(label_material(), kMouseOverMaterial);

    move(150, 150);
    EXPECT_EQ(label_material(), kEnabledMaterial);
}

// Pins that Canvas::remove drops mouse capture held by the removed widget. Pressing inside the
// button acquires capture; removing the captured button clears the capture (the detached subtree
// can no longer receive retargeted events), so the release at (150, 150) hits nothing at all and
// no click fires. The button stays alive in the fixture via m_button. The inside() guard that
// suppresses a capture-retargeted release outside the layout is pinned by
// ReleaseOutsideDoesNotFire.
TEST_F(ButtonTest, ReleaseOutsideAfterRemovalDoesNotClick)
{
    // Press inside the button: it acquires capture and records hover.
    press(30, 20);

    // Remove it while captured. The test fixture keeps the button alive via m_button.
    m_canvas.remove(m_button);

    // Release far outside the button's {10,10,60,30} layout. Capture was dropped by the removal,
    // so the release is not retargeted to the button and reaches no widget.
    release(150, 150);

    EXPECT_EQ(m_clicks, 0);
}

} // namespace
