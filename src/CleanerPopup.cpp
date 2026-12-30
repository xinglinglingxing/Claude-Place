#include "CleanerPopup.hpp"
#include "Backup.hpp"
#include <Geode/ui/Button.hpp>
#include <Geode/ui/Notification.hpp>
#include <algorithm>

using namespace geode::prelude;

static constexpr int PER_PAGE = 5;

// Keeps huge names from stretching popups off screen.
static std::string shortName(std::string text, size_t limit = 24) {
    for (auto& c : text) {
        if (c == '\n' || c == '\r' || c == '<') c = ' ';
    }
    if (text.size() <= limit) return text;
    // Do not cut a UTF-8 character in half.
    while (limit > 0 && (static_cast<unsigned char>(text[limit]) & 0xC0) == 0x80) limit--;
    return text.substr(0, limit) + "...";
}

CleanerPopup* CleanerPopup::create() {
    auto ret = new CleanerPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

void CleanerPopup::addAction(char const* text, CCPoint pos, char const* bg, Function<void()> action) {
    auto sprite = ButtonSprite::create(text, "bigFont.fnt", bg, .8f);
    sprite->setScale(.55f);
    auto button = Button::createWithNode(sprite, [action = std::move(action)](auto*) mutable {
        action();
    });
    button->setPosition(pos);
    m_mainLayer->addChild(button);
}

bool CleanerPopup::init() {
    if (!Popup::init(440.f, 290.f)) return false;
    this->setTitle("Level Cleaner");

    m_input = TextInput::create(260.f, "Part of the level name");
    m_input->setCommonFilter(CommonFilter::Text);
    m_input->setMaxCharCount(30);
    m_input->setPosition({ 160.f, 240.f });
    m_input->setEnterCallback([this](auto const&) { this->runSearch(false); });
    m_mainLayer->addChild(m_input);

    addAction("Search Levels", { 365.f, 240.f }, "GJ_button_01.png", [this] { this->runSearch(false); });

    m_list = CCNode::create();
    m_mainLayer->addChild(m_list);

    addAction("Select All", { 70.f, 50.f }, "GJ_button_02.png", [this] {
        // First press: downloaded levels. Second press: created levels too.
        size_t before = m_selected.size();
        for (auto const& group : m_results) {
            if (!this->isProtected(group) && !group.manualOnly) m_selected.insert(group.key);
        }
        if (m_selected.size() == before) {
            for (auto const& group : m_results) {
                if (!this->isProtected(group)) m_selected.insert(group.key);
            }
        } else if (std::any_of(m_results.begin(), m_results.end(), [this](auto const& g) {
            return g.manualOnly && !this->isProtected(g);
        })) {
            Notification::create("Press again to include MY LEVELS", NotificationIcon::Info)->show();
        }
        this->redrawLater();
    });
    addAction("Clear", { 160.f, 50.f }, "GJ_button_04.png", [this] {
        m_selected.clear();
        this->redrawLater();
    });
    addAction("Refresh", { 240.f, 50.f }, "GJ_button_02.png", [this] { this->runSearch(true); });
    addAction("Undo Last", { 345.f, 50.f }, "GJ_button_03.png", [this] {
        if (!cleaner::canUndo()) {
            Notification::create("Nothing to undo", NotificationIcon::Info)->show();
            return;
        }
        int restored = cleaner::undoLast();
        bool saved = cleaner::saveGame();
        this->runSearch(false);
        Notification::create(
            saved ? fmt::format("Restored {} item(s)", restored) : std::string("Restored, but saving failed"),
            saved ? NotificationIcon::Success : NotificationIcon::Warning
        )->show();
    });

    addAction("Delete Selected", { 130.f, 20.f }, "GJ_button_06.png", [this] {
        this->askDelete(m_selected);
    });
    addAction("Delete All Matches", { 310.f, 20.f }, "GJ_button_06.png", [this] {
        std::set<std::string> all;
        for (auto const& group : m_results) {
            if (!group.manualOnly) all.insert(group.key);
        }
        this->askDelete(std::move(all));
    });

    redraw();
    return true;
}

bool CleanerPopup::isProtected(cleaner::LevelGroup const& group) const {
    if (group.remove.empty()) return true;
    return group.favorite && Mod::get()->getSettingValue<bool>("protect-favorites");
}

void CleanerPopup::runSearch(bool keepSelection) {
    // Refresh repeats the last search; Search uses what is typed now.
    if (!keepSelection || m_query.empty()) {
        m_query = std::string(m_input->getString());
        m_selected.clear();
        m_page = 0;
    }
    m_results = cleaner::search(m_query);

    std::set<std::string> still;
    for (auto const& group : m_results) {
        if (m_selected.contains(group.key) && !isProtected(group)) still.insert(group.key);
    }
    m_selected = std::move(still);
    redrawLater();
}

// Deferred so a row button is never destroyed inside its own callback.
void CleanerPopup::redrawLater() {
    queueInMainThread([self = Ref(this)] { self->redraw(); });
}

void CleanerPopup::redraw() {
    m_list->removeAllChildren();

    auto addText = [this](std::string const& text, CCPoint pos, float scale, ccColor3B color, float anchorX) {
        auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        label->setAnchorPoint({ anchorX, .5f });
        label->setPosition(pos);
        label->limitLabelWidth(330.f, scale, .1f);
        label->setColor(color);
        m_list->addChild(label);
    };

    int total = static_cast<int>(m_results.size());
    int pages = std::max(1, (total + PER_PAGE - 1) / PER_PAGE);
    m_page = std::clamp(m_page, 0, pages - 1);

    auto scan = cleaner::lastScan();
    if (!m_query.empty()) {
        addText(fmt::format("Read: {} downloaded, {} created", scan.downloaded, scan.created),
            { 220.f, 72.f }, .28f, ccc3(200, 200, 200), .5f);
    }

    addText(
        fmt::format("{} match(es) - {} selected - page {}/{}", total, m_selected.size(), m_page + 1, pages),
        { 220.f, 216.f }, .35f, ccWHITE, .5f
    );
    if (total == 0) {
        addText(m_query.empty() ? "Type a name and press Search Levels" : "No levels found",
            { 220.f, 140.f }, .45f, ccWHITE, .5f);
    }

    for (int row = 0; row < PER_PAGE; ++row) {
        int i = m_page * PER_PAGE + row;
        if (i >= total) break;
        auto const& group = m_results[i];
        float y = 192.f - row * 27.f;
        bool locked = isProtected(group);

        auto box = Button::createWithSpriteFrameName(
            m_selected.contains(group.key) ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png",
            [this, key = group.key, locked](auto*) {
                if (locked) {
                    Notification::create("This level is protected", NotificationIcon::Info)->show();
                    return;
                }
                if (!m_selected.erase(key)) m_selected.insert(key);
                this->redrawLater();
            }
        );
        box->setScale(.65f);
        box->setPosition({ 40.f, y });
        if (locked) box->setOpacity(90);
        m_list->addChild(box);

        addText(
            fmt::format("{} by {}", shortName(group.name, 32), group.creator.empty() ? "?" : shortName(group.creator)),
            { 60.f, y + 5.f }, .42f, ccWHITE, 0.f
        );
        addText(
            fmt::format("ID {} - {} item(s) to delete{}{}",
                group.levelID, group.remove.size(),
                group.keptCopies ? fmt::format(" - {} copy(ies) kept", group.keptCopies) : "",
                group.favorite ? " - FAVORITE" : ""),
            { 60.f, y - 7.f }, .27f, ccc3(180, 220, 255), 0.f
        );
    }

    auto addArrow = [this](float x, bool next) {
        auto sprite = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        sprite->setScale(.6f);
        sprite->setFlipX(next);
        auto button = Button::createWithNode(sprite, [this, next](auto*) {
            m_page += next ? 1 : -1;
            this->redrawLater();
        });
        button->setPosition({ x, 138.f });
        m_list->addChild(button);
    };
    if (m_page > 0) addArrow(13.f, false);
    if (m_page < pages - 1) addArrow(427.f, true);
}

void CleanerPopup::askDelete(std::set<std::string> keys) {
    std::set<GJGameLevel*> confirmed;
    std::set<std::string> chosen;
    int copies = 0, kept = 0, protectedCount = 0, own = 0;
    std::string names;

    for (auto const& group : cleaner::search(m_query)) {
        if (!keys.contains(group.key)) continue;
        kept += group.keptCopies;
        if (isProtected(group)) {
            protectedCount++;
            continue;
        }
        chosen.insert(group.key);
        if (group.manualOnly) own++;
        if (chosen.size() <= 3) {
            names += fmt::format("{}{}", names.empty() ? "" : ", ", shortName(group.name, 20));
        }
        for (auto const& item : group.remove) {
            confirmed.insert(item.level.data());
            if (item.source == cleaner::Source::Editor) copies++;
        }
    }
    if (chosen.empty()) {
        Notification::create("Nothing to delete", NotificationIcon::Info)->show();
        return;
    }

    auto text = fmt::format(
        "Delete <cr>{} level(s)</c>?\n"
        "{}{}\n"
        "{} stored item(s), {} from the editor.\n"
        "{} copy(ies) and {} protected level(s) will be kept.\n"
        "A backup is made first.",
        chosen.size(), names, chosen.size() > 3 ? "..." : "",
        confirmed.size(), copies, kept, protectedCount
    );
    if (own > 0) text += fmt::format("\n<cr>Includes {} of YOUR levels!</c>", own);
    createQuickPopup(
        "Confirm deletion", text, "Cancel", "Delete", 380.f,
        [self = Ref(this), chosen, confirmed](FLAlertLayer*, bool yes) {
            if (yes) self->performDelete(chosen, confirmed);
        }
    );
}

void CleanerPopup::performDelete(std::set<std::string> const& keys, std::set<GJGameLevel*> const& confirmed) {
    auto backup = cleaner::createBackup();
    if (backup.isErr()) {
        FLAlertLayer::create(
            "Nothing was deleted",
            fmt::format("Backup failed: {}", backup.unwrapErr()),
            "OK"
        )->show();
        return;
    }
    log::info("Backup created at {}", backup.unwrap());

    std::vector<cleaner::LevelGroup> targets;
    for (auto& group : cleaner::search(m_query)) {
        if (keys.contains(group.key) && !isProtected(group)) targets.push_back(std::move(group));
    }
    auto result = cleaner::remove(targets, confirmed);
    bool saved = cleaner::saveGame();
    this->runSearch(true);

    FLAlertLayer::create(
        "Done",
        fmt::format("Deleted: {}\nAlready gone: {}\nFailed: {}{}",
            result.removed, result.missing, result.failed,
            saved ? "" : "\n<cr>Saving failed. Restart and check.</c>"),
        "OK"
    )->show();
}
