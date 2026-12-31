#include "test_widget.hpp"

#include <khepri/ui/button.hpp>
#include <khepri/ui/canvas.hpp>
#include <khepri/ui/events.hpp>
#include <khepri/ui/layout.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using khepri::test::RecordingWidget;
using khepri::test::StubRenderer;
using khepri::ui::Canvas;
using khepri::ui::Layout;
using khepri::ui::MouseButton;
using khepri::ui::MouseButtonAction;
using khepri::ui::MouseButtonEvent;
using khepri::ui::MouseMoveEvent;
using ::testing::ElementsAre;

namespace {

// A recording widget that captures the mouse when a mouse button is pressed on it.
class CaptureRecordingWidget : public RecordingWidget
{
public:
    CaptureRecordingWidget(const khepri::ui::Layout& layout, std::string_view name,
                           std::vector<std::string>& log)
        : RecordingWidget(layout, name, log)
    {
    }

protected:
    void on_event(const khepri::ui::Event& event) override
    {
        RecordingWidget::on_event(event);
        if (std::holds_alternative<khepri::ui::MousePressEvent>(event)) {
            set_capture();
        }
    }
};

class CanvasEventTest : public ::testing::Test
{
protected:
    void add(const std::shared_ptr<khepri::ui::Widget>& widget)
    {
        m_canvas.add(widget);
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

    int count_containing(const std::string& needle) const
    {
        return static_cast<int>(
            std::count_if(m_log.begin(), m_log.end(), [&](const std::string& entry) {
                return entry.find(needle) != std::string::npos;
            }));
    }

    StubRenderer             m_renderer;
    Canvas                   m_canvas{{200, 200}, m_renderer};
    std::vector<std::string> m_log;
};

TEST_F(CanvasEventTest, EnterFiresRootDownLeaveLeafUpAndDoNotBubble)
{
    auto outer =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {180, 180}), "outer", m_log);
    auto inner =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {50, 50}), "inner", m_log);
    outer->add(inner);
    add(outer);
    m_log.clear();

    move(20, 20);

    EXPECT_THAT(m_log,
                ElementsAre("outer:pre:over(from=null)", "inner:pre:over(from=null)",
                            "inner:on:over(from=null)", "outer:on:over(from=null)",
                            "outer:on:enter(from=null)", "inner:on:enter(from=null)",
                            "outer:pre:move", "inner:pre:move", "inner:on:move", "outer:on:move"));

    m_log.clear();
    move(150, 150);

    EXPECT_THAT(m_log, ElementsAre("outer:pre:out(to=outer)", "inner:pre:out(to=outer)",
                                   "inner:on:out(to=outer)", "outer:on:out(to=outer)",
                                   "outer:pre:over(from=inner)", "outer:on:over(from=inner)",
                                   "inner:on:leave(to=outer)", "outer:pre:move", "outer:on:move"));

    m_log.clear();
    move(250, 250);

    EXPECT_THAT(m_log, ElementsAre("outer:pre:out(to=null)", "outer:on:out(to=null)",
                                   "outer:on:leave(to=null)"));
}

TEST_F(CanvasEventTest, MovingBetweenSiblingsKeepsParentHovered)
{
    auto outer =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {180, 180}), "outer", m_log);
    auto inner =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {50, 50}), "inner", m_log);
    auto sibling =
        std::make_shared<RecordingWidget>(Layout::top_left({70, 10}, {50, 50}), "sibling", m_log);
    outer->add(inner);
    outer->add(sibling);
    add(outer);
    m_log.clear();

    // Move into the first child, then move directly into the second child.
    move(30, 30);
    m_log.clear();
    move(90, 30);

    EXPECT_THAT(m_log, ElementsAre("outer:pre:out(to=sibling)", "inner:pre:out(to=sibling)",
                                   "inner:on:out(to=sibling)", "outer:on:out(to=sibling)",
                                   "outer:pre:over(from=inner)", "sibling:pre:over(from=inner)",
                                   "sibling:on:over(from=inner)", "outer:on:over(from=inner)",
                                   "inner:on:leave(to=sibling)", "sibling:on:enter(from=inner)",
                                   "outer:pre:move", "sibling:pre:move", "sibling:on:move",
                                   "outer:on:move"));

    // The shared parent stays hovered: it gets no enter/leave of its own.
    EXPECT_EQ(count_containing("outer:on:enter"), 0);
    EXPECT_EQ(count_containing("outer:on:leave"), 0);
    EXPECT_EQ(count_containing("outer:pre:enter"), 0);
    EXPECT_EQ(count_containing("outer:pre:leave"), 0);

    // Each child leaves/enters exactly once.
    EXPECT_EQ(count_containing("inner:on:leave"), 1);
    EXPECT_EQ(count_containing("sibling:on:enter"), 1);
}

TEST_F(CanvasEventTest, RelatedWidgets)
{
    // Two sibling root widgets: outer (with inner child) and outer_sibling.
    auto outer =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {180, 180}), "outer", m_log);
    auto inner =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {50, 50}), "inner", m_log);
    outer->add(inner);
    auto outer_sibling = std::make_shared<RecordingWidget>(Layout::top_left({120, 120}, {60, 60}),
                                                           "outer_sibling", m_log);
    add(outer);
    add(outer_sibling);
    m_log.clear();

    // Enter outer/inner first.
    move(30, 30);
    m_log.clear();

    // Move from inner onto the separate root sibling.
    move(150, 150);

    EXPECT_THAT(
        m_log, ElementsAre("outer:pre:out(to=outer_sibling)", "inner:pre:out(to=outer_sibling)",
                           "inner:on:out(to=outer_sibling)", "outer:on:out(to=outer_sibling)",
                           "outer_sibling:pre:over(from=inner)",
                           "outer_sibling:on:over(from=inner)", "inner:on:leave(to=outer_sibling)",
                           "outer:on:leave(to=outer_sibling)", "outer_sibling:on:enter(from=inner)",
                           "outer_sibling:pre:move", "outer_sibling:on:move"));

    m_log.clear();
    move(250, 250);

    EXPECT_THAT(m_log,
                ElementsAre("outer_sibling:pre:out(to=null)", "outer_sibling:on:out(to=null)",
                            "outer_sibling:on:leave(to=null)"));
}

TEST_F(CanvasEventTest, ClipRectExcludesOverflowingChild)
{
    auto outer =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {180, 180}), "outer", m_log);
    outer->clip({0, 0, 20, 20});
    auto inner =
        std::make_shared<RecordingWidget>(Layout::top_left({30, 30}, {40, 40}), "inner", m_log);
    outer->add(inner);
    add(outer);
    m_log.clear();

    // (40, 40) is inside inner's layout (canvas rect {40,40,40,40}) but outside outer's
    // clip rect (canvas rect {10,10,20,20}), so inner is clipped out and outer is the target.
    move(40, 40);

    EXPECT_THAT(m_log, ElementsAre("outer:pre:over(from=null)", "outer:on:over(from=null)",
                                   "outer:on:enter(from=null)", "outer:pre:move", "outer:on:move"));
    EXPECT_EQ(count_containing("inner:"), 0);
}

TEST_F(CanvasEventTest, DisabledAndHiddenSubtreesAreTransparent)
{
    auto outer =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {180, 180}), "outer", m_log);
    auto inner =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {50, 50}), "inner", m_log);
    outer->add(inner);
    add(outer);
    m_log.clear();

    // A disabled child subtree is transparent: the parent is the target.
    inner->enabled(false);
    move(30, 30);

    EXPECT_THAT(m_log, ElementsAre("outer:pre:over(from=null)", "outer:on:over(from=null)",
                                   "outer:on:enter(from=null)", "outer:pre:move", "outer:on:move"));
    EXPECT_EQ(count_containing("inner:"), 0);

    // Reset to an empty hover state, then hide the child and move over it again.
    move(250, 250);
    inner->enabled(true);
    inner->visible(false);
    m_log.clear();
    move(30, 30);

    EXPECT_THAT(m_log, ElementsAre("outer:pre:over(from=null)", "outer:on:over(from=null)",
                                   "outer:on:enter(from=null)", "outer:pre:move", "outer:on:move"));
    EXPECT_EQ(count_containing("inner:"), 0);

    // Disabling the parent removes its whole subtree from hit testing: nothing is hit.
    move(250, 250);
    inner->visible(true);
    outer->enabled(false);
    m_log.clear();
    move(30, 30);

    EXPECT_THAT(m_log, ElementsAre());
}

TEST_F(CanvasEventTest, EventsFollowCapture)
{
    auto outer =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {180, 180}), "outer", m_log);
    auto inner = std::make_shared<CaptureRecordingWidget>(Layout::top_left({10, 10}, {50, 50}),
                                                          "inner", m_log);
    outer->add(inner);
    add(outer);
    m_log.clear();

    // Press on inner; its on_event acquires mouse capture.
    press(30, 30);
    EXPECT_EQ(count_containing("inner:on:press"), 1);
    m_log.clear();

    // Even though (150,150) is outside inner's layout, capture retargets the move to inner
    // and its ancestor chain. The hover chain is unchanged, so only move is dispatched.
    move(150, 150);

    EXPECT_THAT(m_log,
                ElementsAre("outer:pre:move", "inner:pre:move", "inner:on:move", "outer:on:move"));

    // Releasing capture recomputes hover at the same point: inner leaves, outer stays. Capture
    // release is not pointer motion, so the recompute dispatches out/over/leave only -- no move.
    m_log.clear();
    inner->release_capture();

    EXPECT_THAT(m_log, ElementsAre("outer:pre:out(to=outer)", "inner:pre:out(to=outer)",
                                   "inner:on:out(to=outer)", "outer:on:out(to=outer)",
                                   "outer:pre:over(from=inner)", "outer:on:over(from=inner)",
                                   "inner:on:leave(to=outer)"));
}

// Pins that Canvas::remove drops capture held by a widget in the removed subtree. Without the
// clearing, the events below would be retargeted along the capture chain outer->inner.
TEST_F(CanvasEventTest, RemovingCaptureWidgetClearsCapture)
{
    auto outer =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {180, 180}), "outer", m_log);
    auto inner = std::make_shared<CaptureRecordingWidget>(Layout::top_left({10, 10}, {50, 50}),
                                                          "inner", m_log);
    outer->add(inner);
    add(outer);
    m_log.clear();

    // Press on inner; its on_event acquires mouse capture.
    press(30, 30);
    EXPECT_EQ(count_containing("inner:on:press"), 1);

    // Remove the captured subtree. The widgets stay alive in the test fixture, so their weak
    // pointers in the canvas remain valid. The removal itself dispatches out/leave events,
    // which are not the subject of this test.
    m_canvas.remove(outer);
    m_log.clear();

    // Capture is gone with the removed subtree, so events outside the canvas hit nothing.
    move(150, 150);
    EXPECT_THAT(m_log, ElementsAre());

    press(150, 150);
    EXPECT_THAT(m_log, ElementsAre());
}

// Mirrors ScrollPanel: a positive-size clipping container holds a deliberately 0x0 content
// container whose children overflow it. The overflowing child must still be the hit leaf.
TEST_F(CanvasEventTest, OverflowingChildOfZeroSizeContainerIsHoverable)
{
    auto clip_container = std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {180, 180}),
                                                            "clip_container", m_log);
    clip_container->clip({0, 0, 180, 180});

    auto content =
        std::make_shared<RecordingWidget>(Layout::top_left({0, 0}, {0, 0}), "content", m_log);

    auto inner =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {50, 50}), "inner", m_log);

    content->add(inner);
    clip_container->add(content);
    add(clip_container);
    m_log.clear();

    // content's calculated layout is {10,10,0,0}; (30,30) is inside inner's canvas rect
    // {20,20,50,50} and inside the clip container's viewport clip.
    move(30, 30);

    EXPECT_THAT(m_log,
                ElementsAre("clip_container:pre:over(from=null)", "content:pre:over(from=null)",
                            "inner:pre:over(from=null)", "inner:on:over(from=null)",
                            "content:on:over(from=null)", "clip_container:on:over(from=null)",
                            "clip_container:on:enter(from=null)", "content:on:enter(from=null)",
                            "inner:on:enter(from=null)", "clip_container:pre:move",
                            "content:pre:move", "inner:pre:move", "inner:on:move",
                            "content:on:move", "clip_container:on:move"));

    // The positive-size grandchild is the leaf and receives each hover event exactly once.
    EXPECT_EQ(count_containing("inner:on:over"), 1);
    EXPECT_EQ(count_containing("inner:on:enter"), 1);
    EXPECT_EQ(count_containing("inner:on:move"), 1);
}

TEST_F(CanvasEventTest, WidgetRelayoutRecomputesHover)
{
    auto a = std::make_shared<RecordingWidget>(Layout::fill(), "A", m_log);
    auto b = std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {10, 10}), "B", m_log);
    a->add(b);
    add(a);
    m_log.clear();

    move(30, 30);
    m_log.clear();

    b->layout(Layout::top_left({10, 10}, {60, 60}));

    // Relayout is not pointer motion, so the recompute dispatches out/over/enter only; the
    // synthetic trailing moves the old implementation emitted are gone.
    EXPECT_THAT(m_log, ElementsAre("A:pre:out(to=B)", "A:on:out(to=B)", "A:pre:over(from=A)",
                                   "B:pre:over(from=A)", "B:on:over(from=A)", "A:on:over(from=A)",
                                   "B:on:enter(from=A)"));
    EXPECT_EQ(count_containing("A:on:leave"), 0);
}

TEST_F(CanvasEventTest, CanvasResizeRecomputesHover)
{
    auto a = std::make_shared<RecordingWidget>(Layout::fill(), "A", m_log);
    auto b = std::make_shared<RecordingWidget>(Layout::fill(), "B", m_log);
    a->add(b);
    add(a);
    m_log.clear();

    move(150, 150);
    m_log.clear();

    m_canvas.size({100, 100});

    EXPECT_THAT(m_log,
                ElementsAre("A:pre:out(to=null)", "B:pre:out(to=null)", "B:on:out(to=null)",
                            "A:on:out(to=null)", "B:on:leave(to=null)", "A:on:leave(to=null)"));
}

TEST_F(CanvasEventTest, ButtonHoverRelayoutDoesNotRecurse)
{
    auto root =
        std::make_shared<RecordingWidget>(Layout::top_left({10, 10}, {180, 180}), "root", m_log);
    auto button = std::make_shared<khepri::ui::Button>(Layout::top_left({10, 10}, {60, 30}));
    int  clicks = 0;
    button->add_click_listener([&] { ++clicks; });
    root->add(button);
    add(root);
    m_log.clear();

    // Move onto the button (canvas {30,20} is inside the button at {20,20,60,30}).
    // Button::on_event relayouts its label on enter/leave, which re-enters hover recompute.
    move(30, 20);

    EXPECT_FALSE(button->pressed());
    EXPECT_THAT(m_log, ElementsAre("root:pre:over(from=null)", "root:on:over(from=null)",
                                   "root:on:enter(from=null)", "root:pre:move", "root:on:move"));
    EXPECT_EQ(count_containing("root:on:enter"), 1);
    EXPECT_EQ(count_containing("root:on:leave"), 0);

    // A click only fires when the button's hover state was applied by the enter event.
    m_log.clear();
    press(30, 20);
    m_canvas.handle_event(
        MouseButtonEvent{{30, 20}, MouseButton::left, MouseButtonAction::released, {}});
    EXPECT_EQ(clicks, 1);
    EXPECT_FALSE(button->pressed());

    m_log.clear();
    move(250, 250);

    EXPECT_THAT(m_log, ElementsAre("root:pre:out(to=null)", "root:on:out(to=null)",
                                   "root:on:leave(to=null)"));
    EXPECT_EQ(count_containing("root:on:leave"), 1);
    EXPECT_EQ(count_containing("root:on:enter"), 0);
}

} // namespace
