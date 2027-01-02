#pragma once

#include "events.hpp"
#include "renderer.hpp"
#include "widget.hpp"

#include <khepri/math/size.hpp>

#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace khepri::ui {

/**
 * UI Canvas.
 *
 * The canvas is the container for all UI widgets and handles rendering and input event dispatching
 * for all widgets added to the canvas. UI widgets are isolated to a single canvas. Widgets in
 * different canvases cannot interact.
 *
 * A canvas has a virtual pixel size. If this size doesn't match the render target's resolution,
 * the UI if effectively up- or downscaled. All positions and sizes of widgets in the canvas are in
 * its virtual space.
 */
class Canvas final : public InputEventHandler
{
    friend class Widget;

public:
    /**
     * Constructs a canvas.
     *
     * \param[in] size virtual canvas size.
     * \param[in] renderer renderer for rendering the UI with.
     */
    explicit Canvas(const Size& size, Renderer& renderer) : m_size(size), m_renderer(renderer) {}

    /**
     * Returns the size of the canvas.
     */
    const Size& size() const noexcept
    {
        return m_size;
    }

    /**
     * Sets the size of the canvas.
     */
    void size(const Size& size) noexcept;

    /**
     * Handles input events, dispatching to the relevant widgets attached to the canvas based on
     * their position and current focus.
     */
    bool handle_event(const InputEvent& event) override;

    /**
     * Adds a widget to the root of the canvas.
     *
     * \param[in] widget widget to add
     * \throws #khepri::ArgumentError if the widget is already added to a canvas or widget.
     *
     * The canvas holds a reference to the widget as long as its added.
     */
    void add(const std::shared_ptr<Widget>& widget);

    /**
     * Removes a widget from the root of the canvas.
     *
     * \param[in] widget widget to remove
     * \throws #khepri::ArgumentError if the widget is not attached to the root of this canvas.
     */
    void remove(const std::shared_ptr<Widget>& widget);

    /**
     * Renders the canvas
     */
    void render();

private:
    void on_cursor_position(const MousePosition& position) noexcept;
    void on_mouse_button(const MouseButtonEvent& event);
    void on_mouse_scroll(const MouseScrollEvent& event);
    void on_key_event(const KeyEvent& event);

    // Recomputes the hover chain at the current cursor position and dispatches the resulting
    // out/over/leave/enter events. When pointer_moved is true the recompute was triggered by real
    // cursor motion and a trailing MouseMoveEvent is dispatched as well; every other trigger
    // (layout, visibility/enabled, canvas size, add/remove, capture release) passes false and
    // dispatches hover transitions only.
    void update_cursor_target(bool pointer_moved) noexcept;

    void render_widget(Widget& widget, Rect clip_rect) const noexcept;

    static void set_canvas_recursive(Widget& widget, Canvas* canvas) noexcept;

    // Finds the chain of sibling widgets (root to deepest leaf) under the point. The chain is
    // clip- and enabled/visible-filtered. Returns the chain when a widget was found,
    // std::nullopt otherwise.
    static std::optional<std::vector<std::shared_ptr<Widget>>>
    hit_test(std::span<const std::shared_ptr<Widget>> siblings, const Pointi& point,
             Rect clip_rect);

    // Returns the root-to-leaf widget chain for the cursor position, honoring capture. The chain
    // shares ownership, so its widgets stay alive if an event listener removes them from the
    // canvas.
    std::vector<std::shared_ptr<Widget>> hover_chain(const Pointi& point);

    // Dispatches an event to the widget's on_event only (no capture phase or bubbling).
    void dispatch_direct(Widget& widget, const Event& event);

    // Diffs the previous and current hover chains and dispatches out/over/leave/enter, plus a
    // trailing MouseMoveEvent on the new leaf only when pointer_moved is true.
    void dispatch_cursor_change(const Pointi&                            position,
                                std::span<const std::shared_ptr<Widget>> old_chain,
                                std::span<const std::shared_ptr<Widget>> new_chain,
                                bool                                     pointer_moved);

    void send_event(Widget& widget, const Event& event);

    void trickle_event_down(Widget& widget, const Event& event);

    void bubble_event_up(Widget& widget, const Event& event);

    void set_capture(const Widget& widget);
    void release_capture(const Widget& widget);

    void set_focus(Widget& widget);

private:
    Size m_size;

    Renderer& m_renderer;

    std::vector<std::shared_ptr<Widget>> m_root_widgets;

    //
    // Dynamic state
    //

    // Current cursor position (starts at the canvas origin)
    Pointi m_cursor_position{};

    // Current mouse-over widget, used to send mouse-enter/mouse-leave events
    std::weak_ptr<Widget> m_mouse_over_widget;

    // Hover recompute guard: prevents re-entrant dispatch from handlers that relayout.
    bool m_updating_hover{false};
    bool m_hover_dirty{false};

    // Current widget that's capturing mouse events
    std::weak_ptr<Widget> m_capture_widget;

    // Widget that's currently processing the current mouse event
    std::weak_ptr<Widget> m_mouse_event_widget;

    // Widget that has the focus
    std::weak_ptr<Widget> m_focus_widget;
};

} // namespace khepri::ui
