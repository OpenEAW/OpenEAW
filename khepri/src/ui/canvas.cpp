#include <khepri/exceptions.hpp>
#include <khepri/ui/canvas.hpp>
#include <khepri/utility/ranges.hpp>
#include <khepri/utility/scope.hpp>

#include <algorithm>
#include <cassert>
#include <ranges>

namespace khepri::ui {

namespace {

// Builds the root-to-leaf ancestor chain of a hovered widget leaf.
std::vector<Widget*> ancestor_chain(Widget* leaf)
{
    std::vector<Widget*> chain;
    for (Widget* widget = leaf; widget != nullptr; widget = widget->parent()) {
        chain.push_back(widget);
    }
    std::reverse(chain.begin(), chain.end());
    return chain;
}

} // namespace

void Canvas::size(const Size& size) noexcept
{
    if (m_size != size) {
        m_size = size;

        // Re-layout widgets
        for (auto& widget : m_root_widgets) {
            widget->do_layout();
        }

        // The cursor may now be over different widgets, re-check it. The cursor itself did not
        // move, so this recompute dispatches hover transitions but no MouseMoveEvent.
        update_cursor_target(false);
    }
}

bool Canvas::handle_event(const InputEvent& event)
{
    if (const auto* mme = std::get_if<MouseMoveEvent>(&event)) {
        on_cursor_position(mme->position);
        return true;
    }
    if (const auto* mbe = std::get_if<MouseButtonEvent>(&event)) {
        on_mouse_button(*mbe);
        return true;
    }
    if (const auto* mse = std::get_if<MouseScrollEvent>(&event)) {
        on_mouse_scroll(*mse);
        return true;
    }
    if (const auto* ke = std::get_if<KeyEvent>(&event)) {
        on_key_event(*ke);
        return true;
    }
    return false;
}

void Canvas::on_cursor_position(const MousePosition& position) noexcept
{
    Pointi p{position.x, position.y};
    if (m_cursor_position != p) {
        m_cursor_position = p;
        // This is the only trigger backed by real pointer motion.
        update_cursor_target(true);
    }
}

void Canvas::update_cursor_target(bool pointer_moved) noexcept
{
    if (m_updating_hover) {
        m_hover_dirty = true;
        return;
    }

    m_updating_hover = true;

    // Bounded iterations prevent a handler that relayouts on every recompute from livelocking.
    // On exhaustion, debug builds assert to make non-convergence observable; non-debug builds
    // clear the dirty flag and leave hover at the last dispatched chain so the next legitimate
    // recompute starts clean.
    [[maybe_unused]] bool converged = false;
    for (int i = 0; i < 16; ++i) {
        m_hover_dirty = false;

        const Pointi position  = m_cursor_position;
        const auto   new_chain = hover_chain(position);

        std::vector<Widget*> old_chain;
        if (const auto old_leaf = m_mouse_over_widget.lock()) {
            old_chain = ancestor_chain(old_leaf.get());
        }

        const bool same_chain = std::ranges::equal(old_chain, new_chain);

        // A dirty recheck with a stable chain is a no-op (the first iteration already delivered
        // the move for this cursor position).
        if (i > 0 && same_chain) {
            converged = true;
            break;
        }

        // Publish the new leaf before dispatch so a nested recompute (from a handler that
        // relayouts) diffs against the already-updated state instead of replaying this transition.
        m_mouse_over_widget =
            new_chain.empty() ? std::weak_ptr<Widget>{} : new_chain.back()->weak_from_this();

        dispatch_cursor_change(position, old_chain, new_chain, pointer_moved);

        if (!m_hover_dirty) {
            converged = true;
            break;
        }
    }

    assert(converged && "hover recompute did not converge");
    m_hover_dirty    = false;
    m_updating_hover = false;
}

void Canvas::on_mouse_button(const MouseButtonEvent& event)
{
    on_cursor_position(event.position);

    const Pointi position{event.position.x, event.position.y};
    const auto   chain = hover_chain(position);
    if (chain.empty()) {
        return;
    }

    // Keep the clicked widgets alive until the click is handled. A listener may remove them from
    // the canvas, as a combobox does with its listbox when an item is picked.
    const auto chain_owners =
        chain | std::views::transform([](Widget* widget) { return widget->shared_from_this(); }) |
        khepri::ranges::to<std::vector>();

    Widget* widget = chain.back();
    if (event.action == khepri::ui::MouseButtonAction::pressed) {
        send_event(*widget, MousePressEvent{event.position, event.button, event.modifiers});
    } else {
        send_event(*widget, MouseReleaseEvent{event.position, event.button, event.modifiers});
    }

    // Now set focus to the first focusable ancestor of the clicked element
    Widget* w = widget;
    while (w != nullptr && !w->can_focus()) {
        w = w->parent();
    }

    if (w != nullptr) {
        w->focus();
    } else {
        // If we don't find a focusable widget in the hierarchy, don't just clear focus so we
        // maintain keyboard usability.
    }
}

void Canvas::on_mouse_scroll(const MouseScrollEvent& event)
{
    on_cursor_position(event.position);

    const Pointi position{event.position.x, event.position.y};
    const auto   chain = hover_chain(position);
    if (chain.empty()) {
        return;
    }

    send_event(*chain.back(), MouseScrollEvent{event.position, event.scroll_x, event.scroll_y});
}

void Canvas::on_key_event(const KeyEvent& event)
{
    if (const auto focus_widget = m_focus_widget.lock()) {
        if (event.action == KeyAction::pressed) {
            send_event(*focus_widget, KeyPressEvent{event.code, event.modifiers});
        } else {
            send_event(*focus_widget, KeyReleaseEvent{event.code, event.modifiers});
        }
    }
}

void Canvas::add(const std::shared_ptr<Widget>& widget)
{
    if (widget->m_parent != nullptr || widget->m_canvas != nullptr) {
        throw ArgumentError();
    }
    assert(std::find(m_root_widgets.begin(), m_root_widgets.end(), widget) == m_root_widgets.end());
    m_root_widgets.push_back(widget);
    set_canvas_recursive(*widget, this);

    // Layout the widget and its children
    widget->do_layout();

    // The added widget may now have mouse-over status, re-check it (no pointer motion).
    update_cursor_target(false);
}

void Canvas::remove(const std::shared_ptr<Widget>& widget)
{
    if (widget->m_canvas != this) {
        throw ArgumentError();
    }
    const auto it = std::remove(m_root_widgets.begin(), m_root_widgets.end(), widget);
    assert(it != m_root_widgets.end());
    m_root_widgets.erase(it, m_root_widgets.end());
    set_canvas_recursive(*widget, nullptr);

    // Capture held by a widget in the removed subtree is dropped: the subtree is detached from
    // the canvas, so it can no longer receive the events the capture would retarget.
    const auto capture_widget = m_capture_widget.lock();
    if (capture_widget && capture_widget->m_canvas == nullptr) {
        m_capture_widget.reset();
    }

    // The removed widget may have had mouse-over status, re-check it (no pointer motion).
    update_cursor_target(false);
}

void Canvas::render()
{
    m_renderer.begin_render(m_size);
    const Rect clip_rect = {0, 0, m_size.width, m_size.height};
    for (auto& widget : m_root_widgets) {
        // Root clip rect is the entire canvas
        render_widget(*widget, clip_rect);
    }
    m_renderer.end_render();
}

void Canvas::render_widget(Widget& widget, Rect clip_rect) const noexcept
{
    if (!widget.visible()) {
        return;
    }

    if (const auto widget_clip_rect = widget.clip()) {
        const auto& rect                 = widget.calculated_layout();
        const auto  abs_widget_clip_rect = offset(*widget_clip_rect, {rect.x, rect.y});
        const auto  new_clip_rect        = intersect(clip_rect, abs_widget_clip_rect);
        if (!new_clip_rect) {
            // The widget's clip rect does not intersect with the active clip rect, so there's
            // nothing to render.
            return;
        }
        clip_rect = *new_clip_rect;
    }

    widget.render(m_renderer, clip_rect);

    for (auto& child : widget.children()) {
        render_widget(*child, clip_rect);
    }
}

std::optional<std::vector<Widget*>>
Canvas::hit_test(std::span<const std::shared_ptr<Widget>> siblings, const Pointi& point,
                 Rect clip_rect)
{
    // The point must be inside the clip rect inherited from the widgets' ancestors. Clip rects
    // only narrow, so a point outside the active clip cannot hit these siblings or their
    // descendants. This is loop-invariant, so check it once.
    if (!inside(point, clip_rect)) {
        return std::nullopt;
    }

    // Scan in reverse because later siblings visually overlap earlier ones.
    for (auto it = siblings.rbegin(); it != siblings.rend(); ++it) {
        Widget* widget = it->get();

        // Hidden and disabled widgets and their whole subtrees are transparent to hit testing.
        if (!widget->visible() || !widget->enabled()) {
            continue;
        }

        // The widget's own clip rect narrows the area in which its descendants are hit.
        Rect child_clip_rect = clip_rect;
        if (const auto widget_clip_rect = widget->clip()) {
            const Rect layout               = widget->calculated_layout();
            const Rect abs_widget_clip_rect = offset(*widget_clip_rect, {layout.x, layout.y});
            const auto new_clip_rect        = intersect(clip_rect, abs_widget_clip_rect);
            if (!new_clip_rect) {
                // The widget's clip rect does not intersect the active clip rect, so neither
                // the widget nor its descendants can be hit.
                continue;
            }
            child_clip_rect = *new_clip_rect;
        }

        // Descendants are allowed to overflow this widget's layout (e.g. the deliberately 0x0
        // ScrollPanel content container), so recurse before applying the layout-containment gate.
        if (auto child_chain = hit_test(widget->children(), point, child_clip_rect)) {
            // The child chain is root-to-leaf inside the subtree; prepend this widget to keep
            // the whole chain root-to-leaf.
            child_chain->insert(child_chain->begin(), widget);
            return child_chain;
        }

        if (inside(point, widget->calculated_layout())) {
            // No descendant is hit; this widget itself is the deepest target.
            return std::vector<Widget*>{widget};
        }

        // Neither this widget nor a descendant contains the point; try the next sibling.
    }
    return std::nullopt;
}

std::vector<Widget*> Canvas::hover_chain(const Pointi& point)
{
    if (const auto capture_widget = m_capture_widget.lock()) {
        // Capture retargets the pointer to the capturing widget and its ancestors.
        return ancestor_chain(capture_widget.get());
    }

    const Rect canvas_clip_rect{0, 0, m_size.width, m_size.height};
    if (const auto chain = hit_test(m_root_widgets, point, canvas_clip_rect)) {
        return *chain;
    }
    return {};
}

void Canvas::dispatch_direct(Widget& widget, const Event& event)
{
    widget.on_event(event);
}

void Canvas::dispatch_cursor_change(const Pointi& position, std::span<Widget* const> old_chain,
                                    std::span<Widget* const> new_chain, bool pointer_moved)
{
    Widget* old_leaf = old_chain.empty() ? nullptr : old_chain.back();
    Widget* new_leaf = new_chain.empty() ? nullptr : new_chain.back();

    // The common prefix of the chains stays hovered; mismatch stops at the first divergence.
    const std::size_t common = static_cast<std::size_t>(
        std::ranges::mismatch(old_chain, new_chain).in2 - new_chain.begin());

    const MousePosition mouse_position{position.x, position.y};

    // mouseout/mouseover are the bubbling pair and only fire when the deepest widget changes.
    // An unchanged chain (e.g. while mouse capture is active) produces only the trailing move,
    // and that move exists only for a recompute triggered by real pointer motion.
    if (old_leaf != new_leaf) {
        if (old_leaf != nullptr) {
            send_event(*old_leaf, MouseOutEvent{mouse_position, new_leaf});
        }
        if (new_leaf != nullptr) {
            send_event(*new_leaf, MouseOverEvent{mouse_position, old_leaf});
        }
    }

    // mouseleave: direct dispatch, leaf-up over the widgets that left the chain.
    for (std::size_t i = old_chain.size(); i > common; --i) {
        dispatch_direct(*old_chain[i - 1], MouseLeaveEvent{mouse_position, new_leaf});
    }

    // mouseenter: direct dispatch, root-down over the widgets that entered the chain.
    for (std::size_t i = common; i < new_chain.size(); ++i) {
        dispatch_direct(*new_chain[i], MouseEnterEvent{mouse_position, old_leaf});
    }

    // The trailing move reports actual pointer motion only. Hover recomputes triggered by layout,
    // visibility, capture release, etc. must not synthesize a move (a pressed track button would
    // otherwise interpret the recompute position as a drag).
    if (pointer_moved && new_leaf != nullptr) {
        send_event(*new_leaf, MouseMoveEvent{mouse_position});
    }
}

void Canvas::send_event(Widget& widget, const Event& event)
{
    trickle_event_down(widget, event);
    bubble_event_up(widget, event);
}

void Canvas::trickle_event_down(Widget& widget, const Event& event)
{
    if (widget.m_parent) {
        trickle_event_down(*widget.m_parent, event);
    }

    {
        if (std::holds_alternative<MousePressEvent>(event)) {
            // Store that this widget is handling the mouse event, for mouse capture
            m_mouse_event_widget = widget.weak_from_this();
        }
        auto _ = ScopeExit([this] { m_mouse_event_widget.reset(); });

        widget.pre_event(event);
    }
}

void Canvas::bubble_event_up(Widget& widget, const Event& event)
{
    {
        if (std::holds_alternative<MousePressEvent>(event)) {
            // Store that this widget is handling the mouse event, for mouse capture
            m_mouse_event_widget = widget.weak_from_this();
        }
        auto _ = ScopeExit([this] { m_mouse_event_widget.reset(); });

        widget.on_event(event);
    }

    if (widget.m_parent) {
        bubble_event_up(*widget.m_parent, event);
    }
}

void Canvas::set_canvas_recursive(Widget& widget, class Canvas* canvas) noexcept
{
    widget.m_canvas = canvas;
    for (const auto& child : widget.children()) {
        set_canvas_recursive(*child, canvas);
    }
}

void Canvas::set_capture(const Widget& widget)
{
    if (auto w = m_mouse_event_widget.lock()) {
        if (w.get() == &widget) {
            // This widget can set the capture
            m_capture_widget = w;
        }
    }
}

void Canvas::release_capture(const Widget& widget)
{
    if (m_capture_widget.lock().get() == &widget) {
        m_capture_widget.reset();

        // We may now be above another widget; notify them. Capture release is not pointer motion,
        // so only hover transitions are dispatched.
        update_cursor_target(false);
    }
}

void Canvas::set_focus(Widget& widget)
{
    if (auto focus_widget = m_focus_widget.lock()) {
        send_event(*focus_widget, LoseFocusEvent{});
    }

    m_focus_widget = widget.weak_from_this();

    if (auto focus_widget = m_focus_widget.lock()) {
        send_event(*focus_widget, GainFocusEvent{});
    }
}

} // namespace khepri::ui
