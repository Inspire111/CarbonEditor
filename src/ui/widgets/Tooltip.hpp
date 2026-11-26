#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

#include <string>
#include <vector>

namespace carbon {
    // A small box naming what the mouse is over: a title, then detail lines in a quieter color.
    // Its owner decides when it shows and what it describes.
    class Tooltip : public cocos2d::CCNode {
    public:
        static Tooltip* create();

        void setText(std::string const& title, std::vector<std::string> const& details);
        // Shows the box just above a rect in screen space (in points), or below it where the screen
        // ends, and always inside the screen.
        void showAt(cocos2d::CCRect const& target);
        void hide();

    private:
        bool init() override;
        geode::Label* addLabel(float size, cocos2d::ccColor3B color);

        cocos2d::CCDrawNode* m_background = nullptr;
        std::vector<geode::Label*> m_labels;  // the title first; only the first lineCount are shown
        std::size_t m_lineCount = 0;
    };
}
