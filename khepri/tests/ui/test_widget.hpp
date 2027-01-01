#pragma once

#include <khepri/ui/canvas.hpp>
#include <khepri/ui/events.hpp>
#include <khepri/ui/layout.hpp>
#include <khepri/ui/renderer.hpp>
#include <khepri/ui/widget.hpp>

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace khepri::test {

class StubRenderer : public ui::Renderer
{
public:
    void begin_render(const Size& /*canvas_size*/) override {}
    void end_render() override {}
    void render_rects(std::span<const FilledRect> /*rects*/, const Rect& /*clip_rect*/) override {}
    void render_quads(std::span<const Quad> /*quads*/, const Rect& /*clip_rect*/) override {}

    void render_texts(std::span<const Text> texts, const Rect& /*clip_rect*/) override
    {
        for (const auto& t : texts) {
            m_text_materials.push_back(t.material_id);
        }
    }

    const std::vector<Renderer::MaterialId>& text_materials() const noexcept
    {
        return m_text_materials;
    }

private:
    std::vector<Renderer::MaterialId> m_text_materials;
};

class RecordingWidget : public ui::Widget
{
public:
    using ui::Widget::add;

    RecordingWidget(const ui::Layout& layout, std::string_view name, std::vector<std::string>& log)
        : Widget(layout), m_log(log)
    {
        Widget::name(name);
    }

    void clip(const Rect& clip_rect)
    {
        m_clip = clip_rect;
    }
    std::optional<Rect> clip() const noexcept override
    {
        return m_clip;
    }

protected:
    void pre_event(const ui::Event& e) override
    {
        record("pre", e);
    }
    void on_event(const ui::Event& e) override
    {
        record("on", e);
    }

private:
    void record(std::string_view phase, const ui::Event& e);

    std::vector<std::string>& m_log;
    std::optional<Rect>       m_clip;
};

inline void RecordingWidget::record(std::string_view phase, const ui::Event& e)
{
    const auto widget_name = [](const ui::Widget* w) -> std::string {
        return w != nullptr ? std::string(w->name()) : "null";
    };

    std::string entry = std::string(name()) + ":" + std::string(phase) + ":";

    std::visit(
        [&](const auto& ev) {
            using T = std::decay_t<decltype(ev)>;
            if constexpr (std::is_same_v<T, ui::MouseMoveEvent>) {
                entry += "move";
            } else if constexpr (std::is_same_v<T, ui::MouseOverEvent>) {
                entry += "over(from=" + widget_name(ev.from) + ")";
            } else if constexpr (std::is_same_v<T, ui::MouseOutEvent>) {
                entry += "out(to=" + widget_name(ev.to) + ")";
            } else if constexpr (std::is_same_v<T, ui::MouseEnterEvent>) {
                entry += "enter(from=" + widget_name(ev.from) + ")";
            } else if constexpr (std::is_same_v<T, ui::MouseLeaveEvent>) {
                entry += "leave(to=" + widget_name(ev.to) + ")";
            } else if constexpr (std::is_same_v<T, ui::MousePressEvent>) {
                entry += "press";
            } else if constexpr (std::is_same_v<T, ui::MouseReleaseEvent>) {
                entry += "release";
            } else {
                entry += "other";
            }
        },
        e);

    m_log.push_back(std::move(entry));
}

} // namespace khepri::test
