#include "ui/Icons.hpp"

#include "core/Theme.hpp"

#include <cmath>
#include <numbers>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr float kPi = std::numbers::pi_v<float>;
    constexpr ccColor4F kNoColor{0.f, 0.f, 0.f, 0.f};

    // Draws in a unit box: (-1, -1) is the bottom left corner of the icon, (1, 1) the top right.
    class Pen {
    public:
        Pen(CCDrawNode* node, CCPoint center, float size, ccColor4F color)
            : m_node(node), m_center(center), m_half(size / 2.f), m_color(color),
              m_stroke(carbon::theme::iconStroke) {}

        CCPoint at(float x, float y) const {
            return {m_center.x + x * m_half, m_center.y + y * m_half};
        }

        void line(float x1, float y1, float x2, float y2, float weight = 1.f) const {
            m_node->drawSegment(this->at(x1, y1), this->at(x2, y2), m_stroke * weight, m_color);
        }

        void polyline(std::vector<CCPoint> const& points, float weight = 1.f) const {
            for (size_t i = 1; i < points.size(); ++i) {
                this->line(points[i - 1].x, points[i - 1].y, points[i].x, points[i].y, weight);
            }
        }

        // Points along an arc from one angle to another, in radians, counter-clockwise.
        static std::vector<CCPoint> arc(float cx, float cy, float r, float from, float to, int steps = 16) {
            std::vector<CCPoint> points;
            for (int i = 0; i <= steps; ++i) {
                float angle = from + (to - from) * i / steps;
                points.push_back({cx + r * std::cos(angle), cy + r * std::sin(angle)});
            }
            return points;
        }

        void ring(float cx, float cy, float r) const {
            this->polyline(arc(cx, cy, r, 0.f, 2.f * kPi, 24));
        }

        void dot(float x, float y, float r) const {
            m_node->drawDot(this->at(x, y), r * m_half, m_color);
        }

        void fill(std::vector<CCPoint> const& unitPoints) const {
            std::vector<CCPoint> points;
            for (auto const& point : unitPoints) points.push_back(this->at(point.x, point.y));
            m_node->drawPolygon(points.data(), points.size(), m_color, m_stroke, m_color);
        }

    private:
        CCDrawNode* m_node;
        CCPoint m_center;
        float m_half;
        ccColor4F m_color;
        float m_stroke;
    };

    void drawPadlock(Pen const& pen, bool open) {
        pen.fill({{-0.55f, -0.75f}, {0.55f, -0.75f}, {0.55f, 0.f}, {-0.55f, 0.f}});
        auto shackle = Pen::arc(0.f, 0.35f, 0.32f, 0.f, kPi);
        if (open) {
            // The shackle swings up on its left leg.
            for (auto& point : shackle) point.y += 0.25f;
            pen.polyline(shackle);
            pen.line(-0.32f, 0.6f, -0.32f, 0.f);
        }
        else {
            pen.polyline(shackle);
            pen.line(-0.32f, 0.35f, -0.32f, 0.f);
            pen.line(0.32f, 0.35f, 0.32f, 0.f);
        }
    }
}

char const* carbon::iconSprite(Icon icon) {
    switch (icon) {
        case Icon::Leave: return "leave.png";
        case Icon::Settings: return "settings.png";
        case Icon::Pause: return "pause.png";
        case Icon::Music: return "music.png";
        case Icon::Stop: return "stop.png";
        case Icon::Play: return "play.png";
        case Icon::SaveAndPlay: return "save-and-play.png";
        case Icon::Link: return "link.png";
        case Icon::Unlink: return "unlink.png";
        case Icon::Toggle: return "link-controls.png";
        case Icon::Lock: return "lock.png";
        case Icon::Unlock: return "unlock.png";
        case Icon::Layers: return "all-layers.png";
        case Icon::Eye: return "show-ui.png";
        case Icon::EyeOff: return "hide-ui.png";
        default: return nullptr;
    }
}

CCSprite* carbon::createIconSprite(Icon icon, float size) {
    auto name = iconSprite(icon);
    if (!name) return nullptr;
    auto sprite = CCSprite::create(fmt::format("{}/{}", GEODE_MOD_ID, name).c_str());
    if (!sprite) return nullptr;
    // Lucide draws in a 24 unit box with its own margin, so the whole image fills the size.
    auto box = sprite->getContentSize();
    float largest = std::max(box.width, box.height);
    if (largest > 0.f) sprite->setScale(size / largest);
    return sprite;
}

void carbon::drawIcon(CCDrawNode* node, Icon icon, CCPoint center, float size, ccColor4F color) {
    Pen pen(node, center, size, color);

    switch (icon) {
        case Icon::Leave:
            break;
        case Icon::Settings: {
            // A gear: a ring with eight teeth and a hole.
            pen.ring(0.f, 0.f, 0.5f);
            for (int i = 0; i < 8; ++i) {
                float angle = i * kPi / 4.f;
                pen.line(0.55f * std::cos(angle), 0.55f * std::sin(angle),
                         0.85f * std::cos(angle), 0.85f * std::sin(angle), 1.6f);
            }
            pen.ring(0.f, 0.f, 0.15f);
            break;
        }
        case Icon::Pause:
            pen.line(-0.35f, -0.65f, -0.35f, 0.65f, 1.8f);
            pen.line(0.35f, -0.65f, 0.35f, 0.65f, 1.8f);
            break;
        case Icon::Music:
            pen.dot(-0.35f, -0.5f, 0.28f);
            pen.line(-0.1f, -0.5f, -0.1f, 0.75f);
            pen.line(-0.1f, 0.75f, 0.5f, 0.45f);
            break;
        case Icon::Stop:
            pen.fill({{-0.55f, -0.55f}, {0.55f, -0.55f}, {0.55f, 0.55f}, {-0.55f, 0.55f}});
            break;
        case Icon::Play:
            pen.fill({{-0.45f, -0.65f}, {0.65f, 0.f}, {-0.45f, 0.65f}});
            break;
        case Icon::SaveAndPlay:
            // A play triangle inside a ring, so it reads differently from the playtest button.
            pen.ring(0.f, 0.f, 0.85f);
            pen.fill({{-0.25f, -0.4f}, {0.45f, 0.f}, {-0.25f, 0.4f}});
            break;
        case Icon::Link:
            pen.ring(-0.3f, -0.3f, 0.42f);
            pen.ring(0.3f, 0.3f, 0.42f);
            break;
        case Icon::Unlink:
            pen.ring(-0.45f, -0.45f, 0.35f);
            pen.ring(0.45f, 0.45f, 0.35f);
            pen.line(-0.2f, 0.45f, -0.45f, 0.7f);
            pen.line(0.2f, -0.45f, 0.45f, -0.7f);
            break;
        case Icon::Toggle: {
            // A switch: a rounded track with its knob on the right.
            auto track = Pen::arc(0.35f, 0.f, 0.45f, -kPi / 2.f, kPi / 2.f);
            auto left = Pen::arc(-0.35f, 0.f, 0.45f, kPi / 2.f, 3.f * kPi / 2.f);
            track.insert(track.end(), left.begin(), left.end());
            track.push_back(track.front());
            pen.polyline(track);
            pen.dot(0.35f, 0.f, 0.25f);
            break;
        }
        case Icon::ChevronLeft:
            pen.polyline({{0.25f, 0.6f}, {-0.3f, 0.f}, {0.25f, -0.6f}}, 1.2f);
            break;
        case Icon::ChevronRight:
            pen.polyline({{-0.25f, 0.6f}, {0.3f, 0.f}, {-0.25f, -0.6f}}, 1.2f);
            break;
        case Icon::ChevronDown:
            pen.polyline({{-0.6f, 0.25f}, {0.f, -0.3f}, {0.6f, 0.25f}}, 1.2f);
            break;
        case Icon::Check:
            pen.polyline({{-0.65f, 0.f}, {-0.2f, -0.45f}, {0.65f, 0.45f}}, 1.2f);
            break;
        case Icon::Close:
            pen.line(-0.55f, -0.55f, 0.55f, 0.55f, 1.2f);
            pen.line(-0.55f, 0.55f, 0.55f, -0.55f, 1.2f);
            break;
        case Icon::Search:
            // A magnifier: a ring with a handle to the bottom right.
            pen.ring(-0.15f, 0.15f, 0.5f);
            pen.line(0.21f, -0.21f, 0.7f, -0.7f, 1.4f);
            break;
        case Icon::Lock:
            drawPadlock(pen, false);
            break;
        case Icon::Unlock:
            drawPadlock(pen, true);
            break;
        case Icon::Layers:
            // Three stacked sheets.
            pen.polyline({{-0.8f, 0.35f}, {0.f, 0.75f}, {0.8f, 0.35f}, {0.f, -0.05f}, {-0.8f, 0.35f}});
            pen.polyline({{-0.8f, 0.f}, {0.f, -0.4f}, {0.8f, 0.f}});
            pen.polyline({{-0.8f, -0.35f}, {0.f, -0.75f}, {0.8f, -0.35f}});
            break;
        case Icon::Eye:
        case Icon::EyeOff: {
            // An eye: two arcs meeting at the corners, and the iris. Hidden crosses it out.
            auto upper = Pen::arc(0.f, -0.55f, 1.f, kPi * 0.19f, kPi * 0.81f);
            auto lower = Pen::arc(0.f, 0.55f, 1.f, kPi * 1.19f, kPi * 1.81f);
            pen.polyline(upper);
            pen.polyline(lower);
            pen.ring(0.f, 0.f, 0.22f);
            if (icon == Icon::EyeOff) pen.line(-0.7f, -0.7f, 0.7f, 0.7f, 1.2f);
            break;
        }
    }
}

void carbon::drawRoundedRect(CCDrawNode* node, CCRect const& rect, float radius, ccColor4F color) {
    radius = std::min({radius, rect.size.width / 2.f, rect.size.height / 2.f});
    std::vector<CCPoint> points;
    auto corner = [&](float cx, float cy, float from) {
        auto arc = Pen::arc(cx, cy, radius, from, from + kPi / 2.f, 4);
        points.insert(points.end(), arc.begin(), arc.end());
    };
    corner(rect.getMaxX() - radius, rect.getMinY() + radius, -kPi / 2.f);
    corner(rect.getMaxX() - radius, rect.getMaxY() - radius, 0.f);
    corner(rect.getMinX() + radius, rect.getMaxY() - radius, kPi / 2.f);
    corner(rect.getMinX() + radius, rect.getMinY() + radius, kPi);
    node->drawPolygon(points.data(), points.size(), color, 0.f, kNoColor);
}
