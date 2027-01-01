#include "test_widget.hpp"

#include <khepri/ui/canvas.hpp>
#include <khepri/ui/events.hpp>
#include <khepri/ui/layout.hpp>
#include <khepri/ui/scrollbar.hpp>

#include <gtest/gtest.h>

#include <memory>

using khepri::test::StubRenderer;
using khepri::ui::Canvas;
using khepri::ui::Layout;
using khepri::ui::MouseButton;
using khepri::ui::MouseButtonAction;
using khepri::ui::MouseButtonEvent;
using khepri::ui::MouseMoveEvent;
using khepri::ui::Scrollbar;

namespace {

// Geometry for PressingThumbDoesNotScrollUntilDragged.
//
// The scrollbar occupies canvas rect {10,10,20,180}. Its up/down buttons are 20px tall and the
// track thumb is 16x40, so (see Scrollbar constructor / track_button_layout):
//   track area: {10,30,20,140}
//   thumb at range minimum (position 0): {12,30,16,40}
// and calculated_track_range maps cursor y in [50,150] onto scroll positions [0,100]. The thumb
// center at the minimum is y=50; pressing its lower half (y=60) maps to a non-zero position.
constexpr long kBarX      = 10;
constexpr long kBarY      = 10;
constexpr long kBarWidth  = 20;
constexpr long kBarHeight = 180;

constexpr long kUpDownButtonHeight = 20;
constexpr long kThumbWidth         = 16;
constexpr long kThumbHeight        = 40;

constexpr long kRangeMin = 0;
constexpr long kRangeMax = 100;

// Thumb top at position 0 is the track area top (bar top + up-button height).
constexpr long kThumbTopAtMin = kBarY + kUpDownButtonHeight; // 30
// The draggable track starts at the thumb center (calculated_track_range).
constexpr long kTrackMinY = kThumbTopAtMin + kThumbHeight / 2; // 50
constexpr long kPressX    = kBarX + kBarWidth / 2;             // 20, thumb horizontal center
constexpr long kPressY    = kTrackMinY + 10;                   // 60, lower half of the thumb
constexpr long kDragY     = 100; // (100-50)/(150-50) = 0.5 -> position 50

class ScrollbarTest : public ::testing::Test
{
protected:
    ScrollbarTest()
    {
        Scrollbar::Layout layout;
        const Layout      base      = Layout::top_left({kBarX, kBarY}, {kBarWidth, kBarHeight});
        layout.left                 = base.left;
        layout.top                  = base.top;
        layout.right                = base.right;
        layout.bottom               = base.bottom;
        layout.updown_button_height = static_cast<unsigned long>(kUpDownButtonHeight);
        layout.track_button_size    = {static_cast<unsigned long>(kThumbWidth),
                                       static_cast<unsigned long>(kThumbHeight)};

        m_scrollbar = std::make_shared<Scrollbar>(layout);
        m_scrollbar->scroll_range(kRangeMin, kRangeMax);
        m_canvas.add(m_scrollbar);
    }

    bool move(long x, long y)
    {
        return m_canvas.handle_event(MouseMoveEvent{{x, y}});
    }

    bool press(long x, long y)
    {
        return m_canvas.handle_event(
            MouseButtonEvent{{x, y}, MouseButton::left, MouseButtonAction::pressed, {}});
    }

    bool release(long x, long y)
    {
        return m_canvas.handle_event(
            MouseButtonEvent{{x, y}, MouseButton::left, MouseButtonAction::released, {}});
    }

    StubRenderer               m_renderer;
    Canvas                     m_canvas{{200, 200}, m_renderer};
    std::shared_ptr<Scrollbar> m_scrollbar;
};

// Regression: pressing the thumb (without moving the mouse) must not drag it to the press point.
// The press relayouts the Button label, which re-enters hover recompute; that recompute used to
// synthesize a MouseMoveEvent at the press position while the track button was already pressed,
// jumping the scroll position. Only a genuine pointer move may drag the thumb.
TEST_F(ScrollbarTest, PressingThumbDoesNotScrollUntilDragged)
{
    ASSERT_GT(kPressY, kTrackMinY);
    ASSERT_LT(kPressY, kThumbTopAtMin + kThumbHeight);

    // Press the lower half of the thumb with no preceding mouse move.
    press(kPressX, kPressY);
    EXPECT_EQ(m_scrollbar->scroll_position(), kRangeMin);

    // A real mouse move to a different y still drags the thumb.
    move(kPressX, kDragY);
    EXPECT_EQ(m_scrollbar->scroll_position(), (kRangeMin + kRangeMax) / 2);

    // Releasing ends the drag and leaves the position stable; later motion does not drag.
    release(kPressX, kDragY);
    EXPECT_EQ(m_scrollbar->scroll_position(), (kRangeMin + kRangeMax) / 2);

    move(kPressX, 140);
    EXPECT_EQ(m_scrollbar->scroll_position(), (kRangeMin + kRangeMax) / 2);
}

} // namespace
