#include "CleanerPopup.hpp"
#include <Geode/modify/CreatorLayer.hpp>
#include <Geode/ui/Button.hpp>

using namespace geode::prelude;

class $modify(LevelCleanerCreatorLayer, CreatorLayer) {
    bool init() {
        if (!CreatorLayer::init()) return false;

        auto sprite = ButtonSprite::create("Level Cleaner", "bigFont.fnt", "GJ_button_06.png", .8f);
        sprite->setScale(.6f);
        auto button = Button::createWithNode(sprite, [](auto*) {
            CleanerPopup::create()->show();
        });
        auto size = CCDirector::get()->getWinSize();
        button->setPosition({ size.width / 2.f, 14.f });
        button->setID("open-button"_spr);
        this->addChild(button, 10);
        return true;
    }
};
