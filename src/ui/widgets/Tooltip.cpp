#include "ui/widgets/Tooltip.hpp"

#include "core/Theme.hpp"
#include "ui/Icons.hpp"

#include <algorithm>

using namespace geode::prelude;

carbon::Tooltip* carbon::Tooltip::create() {
    auto ret = new Tooltip();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::Tooltip::init() {
    if (!CCNode::init()) return false;

    m_background = CCDrawNode::create();
    m_background->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_background);

    this->setVisible(false);
    return true;
}

Label* carbon::Tooltip::addLabel(float size, ccColor3B color) {
    auto label = Label::create("", theme::fontRegular);
    label->setScale(size / theme::fontEm);
    label->setColor(color);
    label->setAnchorPoint({0.f, 1.f});
    this->addChild(label);
    m_labels.push_back(label);
    return label;
}

void carbon::Tooltip::setText(std::string const& title, std::vector<std::string> const& details) {
    // Labels are kept and reused, so changing the text every hover allocates nothing new.
    std::vector<std::string const*> lines{&title};
    for (auto const& detail : details) lines.push_back(&detail);

    while (m_labels.size() < lines.size()) {
        bool isTitle = m_labels.empty();
        this->addLabel(isTitle ? theme::bodyText : theme::smallText, isTitle ? theme::textPrimary : theme::textSecondary);
    }
    for (std::size_t i = 0; i < m_labels.size(); ++i) {
        bool shown = i < lines.size();
        m_labels[i]->setVisible(shown);
        if (shown) m_labels[i]->setString(lines[i]->c_str());
    }
    m_lineCount = lines.size();

    // Lines stack down from the top left corner.
    float width = 0.f;
    float height = 0.f;
    for (std::size_t i = 0; i < m_lineCount; ++i) {
        auto size = m_labels[i]->getScaledContentSize();
        width = std::max(width, size.width);
        height += size.height + (i > 0 ? theme::tooltipLineGap : 0.f);
    }
    width += 2 * theme::tooltipPadding;
    height += 2 * theme::tooltipPadding;
    this->setContentSize({width, height});

    float top = height - theme::tooltipPadding;
    for (std::size_t i = 0; i < m_lineCount; ++i) {
        m_labels[i]->setPosition({theme::tooltipPadding, top});
        top -= m_labels[i]->getScaledContentSize().height + theme::tooltipLineGap;
    }

    m_background->clear();
    drawRoundedRect(m_background, {0.f, 0.f, width, height}, theme::cornerRadius, theme::toColor4F(theme::border));
    drawRoundedRect(
        m_background,
        {theme::dividerWidth, theme::dividerWidth, width - 2 * theme::dividerWidth, height - 2 * theme::dividerWidth},
        theme::cornerRadius,
        theme::toColor4F(theme::bgSection)
    );
}

void carbon::Tooltip::showAt(CCRect const& target) {
    auto screen = CCDirector::get()->getWinSize();
    auto size = this->getContentSize();

    // Centered above the target, or below it when there is no room above. The top bar covers the
    // top of the screen.
    float top = screen.height - theme::topBarHeight;
    float x = target.getMidX() - size.width / 2.f;
    float y = target.getMaxY() + theme::tooltipOffset;
    if (y + size.height > top) y = target.getMinY() - theme::tooltipOffset - size.height;
    x = std::clamp(x, 0.f, std::max(0.f, screen.width - size.width));
    y = std::clamp(y, 0.f, std::max(0.f, top - size.height));

    auto parent = this->getParent();
    this->setPosition(parent ? parent->convertToNodeSpace({x, y}) : CCPoint{x, y});
    this->setVisible(true);
}

void carbon::Tooltip::hide() {
    this->setVisible(false);
}
