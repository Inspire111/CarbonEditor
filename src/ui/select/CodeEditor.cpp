#include "ui/select/CodeEditor.hpp"

#include "core/Theme.hpp"
#include "query/Assist.hpp"
#include "ui/Icons.hpp"
#include "ui/widgets/CoverableInput.hpp"

#include <algorithm>

using namespace geode::prelude;

namespace {
    constexpr char const* kPlaceholder = "SELECT * WHERE group = 1";
    // Long enough for any query worth saving.
    constexpr std::size_t kMaxLength = 8000;

    ccColor4B toColor4B(ccColor3B color, float opacity = 1.f) {
        return {color.r, color.g, color.b, static_cast<GLubyte>(opacity * 255.f + 0.5f)};
    }

    ccColor3B colorOf(carbon::query::Highlight kind) {
        using carbon::query::Highlight;
        namespace theme = carbon::theme;
        switch (kind) {
            case Highlight::Keyword: return theme::codeKeyword;
            case Highlight::Property: return theme::codeProperty;
            case Highlight::Option: return theme::codeOption;
            case Highlight::Name: return theme::codeName;
            case Highlight::Number: return theme::codeNumber;
            case Highlight::String: return theme::codeString;
            case Highlight::Comment: return theme::codeComment;
            case Highlight::Symbol: return theme::codeSymbol;
        }
        return theme::codeName;
    }

    std::size_t utf8Length(unsigned char lead) {
        if (lead < 0x80) return 1;
        if ((lead >> 5) == 0x6) return 2;
        if ((lead >> 4) == 0xE) return 3;
        if ((lead >> 3) == 0x1E) return 4;
        return 1;
    }
}

carbon::CodeEditor* carbon::CodeEditor::create(CCSize size) {
    auto ret = new CodeEditor();
    if (ret->init(size)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::CodeEditor::init(CCSize size) {
    if (!CCNode::init()) return false;
    this->setAnchorPoint({0.f, 0.f});
    this->setContentSize(size);

    m_frame = CCDrawNode::create();
    m_frame->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_frame);

    float textScale = theme::bodyText / theme::fontEm;
    m_input = CoverableInput::create(
        {size.width - 2 * theme::codePadding, size.height - 2 * theme::codePadding}, kPlaceholder, theme::fontRegular, true
    );
    m_input->hideBG();
    m_input->setAnchorPoint({0.f, 0.f});
    m_input->setPosition({theme::codePadding, theme::codePadding});
    m_input->setAlignment(Label::Alignment::Left);
    // The field clips at its edges, so a caret at the start of a line needs room to show.
    m_input->setPadding({theme::codeCaretRoom, 0.f});
    m_input->setFontScale(textScale);
    m_input->setPlaceholderScale(textScale);
    // White, so each letter shows the color it is given (recolor) as it is.
    m_input->setTextColor({255, 255, 255, 255});
    m_input->setPlaceholderColor(toColor4B(theme::textSecondary));
    m_input->setCaretColor(toColor4B(theme::accent));
    m_input->setSelectionColor(toColor4B(theme::accent, 2 * theme::accentSoftOpacity));
    // Comments and strings may hold anything.
    m_input->setFilter("");
    m_input->setMaxCharCount(kMaxLength);
    // Long names scroll sideways rather than break.
    m_input->setWrap(false);
    m_input->setCallback([this](std::string const&) { this->onTextChanged(); });
    m_input->setFocusCallback([this](TextInput::FocusState state) {
        m_focused = state == TextInput::FocusState::Focused;
        this->drawFrame();
    });
    this->addChild(m_input);

    m_underline = CCDrawNode::create();
    m_underline->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    this->addChild(m_underline, 1);

    this->drawFrame();
    return true;
}

void carbon::CodeEditor::drawFrame() {
    // Like the panel's fields: the accent outline while typing.
    m_frame->clear();
    auto size = this->getContentSize();
    drawRoundedRect(m_frame, {0.f, 0.f, size.width, size.height}, theme::cornerRadius, theme::toColor4F(m_focused ? theme::accent : theme::border));
    drawRoundedRect(
        m_frame,
        {theme::dividerWidth, theme::dividerWidth, size.width - 2 * theme::dividerWidth, size.height - 2 * theme::dividerWidth},
        theme::cornerRadius, theme::toColor4F(theme::bgField)
    );
}

std::string const& carbon::CodeEditor::text() const {
    return m_input->getString();
}

void carbon::CodeEditor::setText(std::string const& text) {
    m_input->setString(text, false);
    std::size_t codepoints = 0;
    for (std::size_t i = 0; i < text.size(); i += utf8Length(static_cast<unsigned char>(text[i]))) ++codepoints;
    m_input->setCursorPos(static_cast<int>(codepoints));
    this->onTextChanged();
}

void carbon::CodeEditor::onTextChanged() {
    this->recolor();
    if (m_onChange) m_onChange();
}

void carbon::CodeEditor::setCoveredBy(std::function<bool(CCPoint)> covered) {
    m_input->setCoveredBy(std::move(covered));
}

void carbon::CodeEditor::setPassThrough(std::function<bool(CCPoint)> through) {
    m_input->setPassThrough(std::move(through));
}

void carbon::CodeEditor::focus() {
    m_input->focus();
}

void carbon::CodeEditor::unfocus() {
    m_input->unfocus();
}

bool carbon::CodeEditor::contains(CCPoint screenPoint) {
    if (!geode::cocos::nodeIsVisible(this)) return false;
    auto local = this->convertToNodeSpace(screenPoint);
    auto size = this->getContentSize();
    return CCRect{0.f, 0.f, size.width, size.height}.containsPoint(local);
}

std::size_t carbon::CodeEditor::codepointOf(std::size_t byte) const {
    auto const& text = this->text();
    std::size_t codepoint = 0;
    for (std::size_t i = 0; i < text.size() && i < byte; i += utf8Length(static_cast<unsigned char>(text[i]))) ++codepoint;
    return codepoint;
}

std::size_t carbon::CodeEditor::byteOf(std::size_t codepoint) const {
    auto const& text = this->text();
    std::size_t byte = 0;
    for (std::size_t i = 0; i < codepoint && byte < text.size(); ++i) byte += utf8Length(static_cast<unsigned char>(text[byte]));
    return std::min(byte, text.size());
}

std::size_t carbon::CodeEditor::caret() const {
    return this->byteOf(static_cast<std::size_t>(std::max(0, m_input->getCursorPos())));
}

void carbon::CodeEditor::replace(std::size_t start, std::size_t end, std::string const& with) {
    // Typing over a selection replaces it, as the keyboard does.
    auto from = static_cast<int>(this->codepointOf(start));
    auto to = static_cast<int>(this->codepointOf(end));
    if (to > from) m_input->setSelection(from, to);
    else m_input->setCursorPos(from);
    m_input->insert(with);
}

void carbon::CodeEditor::insert(std::string const& text) {
    m_input->insert(text);
}

float carbon::CodeEditor::lineHeight() {
    auto label = m_input->getContentLabel();
    return label->getLineHeight() * label->getScale();
}

CCPoint carbon::CodeEditor::screenPosition(std::size_t offset) {
    auto label = m_input->getContentLabel();
    if (auto position = label->getCursorPosition(this->codepointOf(offset))) {
        return label->convertToWorldSpace(*position);
    }
    // Nothing typed yet: the first line's start.
    return m_input->convertToWorldSpace({0.f, m_input->getContentSize().height - this->lineHeight()});
}

void carbon::CodeEditor::recolor() {
    auto label = m_input->getContentLabel();
    auto const& text = this->text();
    if (text.empty()) return;
    // Colors set before the text is laid out would be lost.
    label->validate();

    std::vector<ccColor3B> colors(text.size(), theme::codeName);
    for (auto const& span : query::highlight(text)) {
        auto color = colorOf(span.kind);
        for (std::size_t i = span.span.start; i < span.span.end() && i < colors.size(); ++i) colors[i] = color;
    }
    std::vector<std::size_t> offsets;  // each codepoint's first byte
    for (std::size_t i = 0; i < text.size(); i += utf8Length(static_cast<unsigned char>(text[i]))) offsets.push_back(i);

    // Every letter the label draws, by the codepoint it draws; spaces and line breaks draw nothing.
    std::vector<std::uint32_t> drawn;
    for (auto const& glyph : label->getGlyphInfos()) {
        if (glyph.kind == Label::GlyphKind::Glyph) drawn.push_back(glyph.stringIndex);
    }
    for (std::uint32_t i = 0; i < drawn.size(); ++i) {
        auto codepoint = drawn[i];
        auto color = codepoint < offsets.size() ? colors[offsets[codepoint]] : theme::codeName;
        label->setCharColor(i, {color.r, color.g, color.b, 255});
    }
}

void carbon::CodeEditor::setError(std::optional<query::Span> span) {
    m_error = span;
    this->drawError();
}

void carbon::CodeEditor::drawError() {
    m_underline->clear();
    auto label = m_input->getContentLabel();
    m_drawnAt = label->getPosition();
    if (!m_error) return;

    // Only what the field shows: lines scrolled out of it, and the parts beside it, aren't drawn.
    auto size = this->getContentSize();
    CCRect inside{theme::codePadding, theme::codePadding, size.width - 2 * theme::codePadding, size.height - 2 * theme::codePadding};
    auto color = theme::toColor4F(theme::danger);
    auto toLocal = [&](CCPoint point) { return this->convertToNodeSpace(label->convertToWorldSpace(point)); };
    auto underline = [&](CCPoint from, CCPoint to) {
        if (from.y < inside.getMinY() || from.y > inside.getMaxY()) return;
        from.x = std::clamp(from.x, inside.getMinX(), inside.getMaxX());
        to.x = std::clamp(to.x, inside.getMinX(), inside.getMaxX());
        if (to.x - from.x < 0.5f) return;
        m_underline->drawSegment(from, to, theme::codeErrorStroke, color);
    };

    auto start = this->codepointOf(m_error->start);
    auto end = this->codepointOf(m_error->end());
    bool drew = false;
    if (end > start) {
        for (auto const& rect : label->getRangeRects(start, end)) {
            auto from = toLocal({rect.getMinX(), rect.getMinY()});
            auto to = toLocal({rect.getMaxX(), rect.getMinY()});
            if (to.x - from.x < theme::codeErrorMinWidth) to.x = from.x + theme::codeErrorMinWidth;
            underline(from, to);
            drew = true;
        }
    }
    // An error at a place rather than a stretch, such as the end of the query: a short mark there.
    if (!drew) {
        if (auto position = label->getCursorPosition(start)) {
            auto from = toLocal(*position);
            underline(from, {from.x + theme::codeErrorMinWidth, from.y});
        }
    }
}

void carbon::CodeEditor::scroll(float notches) {
    // The field reads the wheel as cocos does (down is positive) and scrolls a tenth of it in lines.
    m_input->scrollWheel(-notches * 10.f * static_cast<float>(theme::codeScrollLines), 0.f);
}

void carbon::CodeEditor::refresh() {
    if (m_error && m_input->getContentLabel()->getPosition() != m_drawnAt) this->drawError();
}
