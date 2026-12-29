#pragma once
#include "LevelLibrary.hpp"
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>

class CleanerPopup : public geode::Popup {
public:
    static CleanerPopup* create();

private:
    bool init();
    void addAction(char const* text, cocos2d::CCPoint pos, char const* bg, geode::Function<void()> action);
    void runSearch(bool keepSelection);
    void redraw();
    void redrawLater();
    void askDelete(std::set<std::string> keys);
    void performDelete(std::set<std::string> const& keys, std::set<GJGameLevel*> const& confirmed);
    bool isProtected(cleaner::LevelGroup const& group) const;

    geode::TextInput* m_input = nullptr;
    cocos2d::CCNode* m_list = nullptr;
    std::string m_query;
    std::vector<cleaner::LevelGroup> m_results;
    std::set<std::string> m_selected;
    int m_page = 0;
};
