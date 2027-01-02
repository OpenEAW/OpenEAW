#include "test_widget.hpp"

#include <khepri/ui/canvas.hpp>
#include <khepri/ui/combobox.hpp>
#include <khepri/ui/events.hpp>
#include <khepri/ui/layout.hpp>

#include <gtest/gtest.h>

#include <memory>
#include <string_view>
#include <vector>

using khepri::test::StubRenderer;
using khepri::ui::Canvas;
using khepri::ui::Combobox;
using khepri::ui::Layout;
using khepri::ui::MouseButton;
using khepri::ui::MouseButtonAction;
using khepri::ui::MouseButtonEvent;

namespace {

class ComboboxTest : public ::testing::Test
{
protected:
    ComboboxTest()
    {
        Combobox::Style style;
        // A listbox ignores clicks until it has a font. Nothing is drawn, so any ID will do.
        style.dropdown_listbox.labels.font = 0;
        m_combobox->style(style);
        m_combobox->items(std::vector<std::u16string_view>{u"first", u"second"});
        m_combobox->select(0);
        m_canvas.add(m_combobox);
    }

    void click(long x, long y)
    {
        m_canvas.handle_event(
            MouseButtonEvent{{x, y}, MouseButton::left, MouseButtonAction::pressed, {}});
        m_canvas.handle_event(
            MouseButtonEvent{{x, y}, MouseButton::left, MouseButtonAction::released, {}});
    }

    StubRenderer              m_renderer;
    Canvas                    m_canvas{{200, 300}, m_renderer};
    std::shared_ptr<Combobox> m_combobox = std::make_shared<Combobox>(
        Combobox::Layout{Layout::top_left({0, 0}, {200, 20}), 20, 10, 0, {}});
};

TEST_F(ComboboxTest, ClickingAnItemSelectsItAndClosesTheListbox)
{
    // The dropdown button is the rightmost 20 pixels. The listbox opens below the combobox, with
    // lines of 20 pixels.
    click(190, 10);

    // Picking an item destroys the listbox while the canvas is still sending it the press.
    click(50, 50);
    EXPECT_EQ(m_combobox->selection(), 1);

    // The listbox is closed, so clicking where the first item was does nothing.
    click(50, 30);
    EXPECT_EQ(m_combobox->selection(), 1);
}

} // namespace
