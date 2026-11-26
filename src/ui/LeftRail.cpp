#include "ui/LeftRail.hpp"

#include "core/EditorBridge.hpp"
#include "core/Theme.hpp"
#include "ui/widgets/IconButton.hpp"

using namespace geode::prelude;

using VanillaButton = carbon::EditorBridge::VanillaButton;

carbon::LeftRail::LeftRail(EditorBridge& bridge) : m_bridge(bridge) {}

carbon::LeftRail* carbon::LeftRail::create(EditorBridge& bridge) {
    auto ret = new LeftRail(bridge);
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool carbon::LeftRail::init() {
    if (!CCNode::init()) return false;

    m_background = CCLayerColor::create(ccc4(theme::bgPanel.r, theme::bgPanel.g, theme::bgPanel.b, 255));
    this->addChild(m_background);
    m_border = CCLayerColor::create(ccc4(theme::border.r, theme::border.g, theme::border.b, 255));
    this->addChild(m_border);

    m_menu = CCMenu::create();
    m_menu->setPosition({0.f, 0.f});
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setAnchorPoint({0.f, 0.f});
    this->addChild(m_menu);

    auto& bridge = m_bridge;
    m_settings = this->addButton(Icon::Settings, [&bridge] { bridge.openSettings(); });
    m_pause = this->addButton(Icon::Pause, [&bridge] { bridge.openPauseMenu(); });

    m_music = this->addButton(Icon::Music, [&bridge] { bridge.press(VanillaButton::MusicPlayback); });
    // Vanilla's playtest button starts, pauses and resumes the playtest.
    m_playtest = this->addButton(Icon::Play, [&bridge] { bridge.press(VanillaButton::Playtest); });
    m_playtest->setActiveColor(theme::success);
    m_stop = this->addButton(Icon::Stop, [&bridge] { bridge.press(VanillaButton::StopPlaytest); });
    m_saveAndPlay = this->addButton(Icon::SaveAndPlay, [&bridge] { bridge.saveAndPlay(); });

    m_link = this->addButton(Icon::Link, [&bridge] { bridge.press(VanillaButton::Link); });
    m_unlink = this->addButton(Icon::Unlink, [&bridge] { bridge.press(VanillaButton::Unlink); });
    // Linking changes nothing visible on the rail, so these two flash to confirm the click.
    m_link->setPulseOnClick(true);
    m_unlink->setPulseOnClick(true);
    m_enableLink = this->addButton(Icon::Toggle, [&bridge] { bridge.press(VanillaButton::EnableLink); });

    for (int i = 0; i < 2; ++i) {
        auto divider = CCLayerColor::create(ccc4(theme::border.r, theme::border.g, theme::border.b, 255));
        this->addChild(divider);
        m_dividers.push_back(divider);
    }

    this->refresh();
    return true;
}

carbon::IconButton* carbon::LeftRail::addButton(Icon icon, std::function<void()> onClick) {
    auto button = IconButton::create(icon, theme::railButton, std::move(onClick));
    m_menu->addChild(button);
    return button;
}

void carbon::LeftRail::layout(CCSize screen) {
    this->setContentSize({theme::railWidth, screen.height});
    m_background->setContentSize({theme::railWidth, screen.height});
    m_border->setContentSize({theme::dividerWidth, screen.height});
    m_border->setPosition({theme::railWidth - theme::dividerWidth, 0.f});
    m_menu->setContentSize({theme::railWidth, screen.height});

    // Buttons stack down from the top, in three groups with a divider between groups.
    std::vector<std::vector<IconButton*>> groups{
        {m_settings, m_pause},
        {m_music, m_playtest, m_stop, m_saveAndPlay},
        {m_link, m_unlink, m_enableLink},
    };
    float x = (theme::railWidth - theme::dividerWidth) / 2.f;
    float top = screen.height - theme::railGap;
    for (size_t g = 0; g < groups.size(); ++g) {
        if (g > 0) {
            top -= theme::railGroupGap - theme::railGap;
            auto divider = m_dividers[g - 1];
            float width = theme::railButton;
            divider->setContentSize({width, theme::dividerWidth});
            divider->setPosition({x - width / 2.f, top + (theme::railGroupGap - theme::railGap) / 2.f});
        }
        for (auto button : groups[g]) {
            button->setPosition({x, top - theme::railButton / 2.f});
            top -= theme::railButton + theme::railGap;
        }
    }
}

void carbon::LeftRail::refresh() {
    bool playtesting = m_bridge.isPlaytesting();
    bool running = m_bridge.isPlaytestRunning();

    m_music->setIcon(m_bridge.isMusicPlaying() ? Icon::Stop : Icon::Music);
    m_music->setEnabled(m_bridge.isEnabled(VanillaButton::MusicPlayback));

    m_playtest->setIcon(running ? Icon::Pause : Icon::Play);
    m_playtest->setActive(playtesting);
    m_playtest->setEnabled(m_bridge.isEnabled(VanillaButton::Playtest));
    m_stop->setEnabled(playtesting && m_bridge.isEnabled(VanillaButton::StopPlaytest));
    m_saveAndPlay->setEnabled(!playtesting);

    // Vanilla shows the link controls only when they are turned on in GD's editor settings.
    m_link->setVisible(m_bridge.isShown(VanillaButton::Link));
    m_link->setEnabled(m_bridge.isEnabled(VanillaButton::Link));
    m_unlink->setVisible(m_bridge.isShown(VanillaButton::Unlink));
    m_unlink->setEnabled(m_bridge.isEnabled(VanillaButton::Unlink));
    m_enableLink->setVisible(m_bridge.isShown(VanillaButton::EnableLink));
    m_enableLink->setEnabled(m_bridge.isEnabled(VanillaButton::EnableLink));
    m_enableLink->setActive(m_bridge.areLinkControlsOn());
    m_dividers[1]->setVisible(m_link->isVisible() || m_unlink->isVisible() || m_enableLink->isVisible());
}
