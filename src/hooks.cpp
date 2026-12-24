#include "SongPicker.hpp"

#include <Geode/modify/CustomSongWidget.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

using namespace geode::prelude;

// "Levels that use this song" button on every song
class $modify(SongWidgetHook, CustomSongWidget) {
    struct Fields {
        CCMenuItemSpriteExtra* button = nullptr;
    };

    bool init(
        SongInfoObject* song, CustomSongDelegate* delegate, bool showSelect, bool showPlay,
        bool showDownload, bool isRobtop, bool unk1, bool isLibrary, int unk2, bool unk3, bool unk4
    ) {
        if (!CustomSongWidget::init(
            song, delegate, showSelect, showPlay, showDownload, isRobtop, unk1, isLibrary, unk2, unk3, unk4
        )) return false;

        if (!m_buttonMenu) return true;

        auto spr = ButtonSprite::create(
            "Levels that use this song", "bigFont.fnt", "GJ_button_01.png", .8f
        );
        limitNodeWidth(spr, m_isInCell || m_isMusicLibrary ? 95.f : 135.f, 1.f, .1f);

        auto button = CCMenuItemSpriteExtra::create(
            spr, this, menu_selector(SongWidgetHook::onSongLevels)
        );
        button->setID("levels-button"_spr);
        m_buttonMenu->addChild(button, 10);
        m_fields->button = button;

        this->updateLevelsButton();
        return true;
    }

    // The widget reuses itself for different songs, so keep the button in sync
    void updateSongInfo() {
        CustomSongWidget::updateSongInfo();
        this->updateLevelsButton();
    }

    Song getSong() {
        if (m_isRobtopSong) {
            return songs::official(m_songInfoObject ? m_songInfoObject->m_songID : -1);
        }
        int id = m_customSongID;
        if (id <= 0 && m_songInfoObject) id = m_songInfoObject->m_songID;
        return songs::custom(id);
    }

    void updateLevelsButton() {
        auto button = m_fields->button;
        if (!button) return;

        bool const inList = m_isInCell || m_isMusicLibrary;
        button->setVisible(
            songs::canOpenLevels() && this->getSong().isValid() &&
            (!inList || Mod::get()->getSettingValue<bool>("show-in-lists"))
        );

        auto const size = button->getScaledContentSize();
        CCPoint pos;
        if (!inList && m_bgSpr) {
            // Sits on the top edge of the song box, on the right
            auto const box = m_bgSpr->boundingBox();
            pos = ccp(box.getMaxX() - size.width / 2 - 8.f, box.getMaxY());
        }
        else if (m_songIDLabel) {
            // List rows are short, so go right after the song ID
            pos = ccp(m_songIDLabel->boundingBox().getMaxX() + size.width / 2 + 6.f, m_songIDLabel->getPositionY());
        }
        // Widget space to menu space, without going through a popup that's still zooming in
        button->setPosition(CCPointApplyAffineTransform(pos, m_buttonMenu->parentToNodeTransform()));
    }

    void onSongLevels(CCObject*) {
        songs::openLevels(this->getSong());
    }
};

// Sort, rated and song buttons on the level list
class $modify(SongBrowserHook, LevelBrowserLayer) {
    struct Fields {
        std::vector<std::pair<SearchType, ButtonSprite*>> sorts;
        ButtonSprite* rated = nullptr;
        ButtonSprite* featured = nullptr;
    };

    static bool isSongSearch(GJSearchObject* search) {
        return search && search->m_songFilter && search->m_songID > 0 && !search->m_searchIsOverlay;
    }

    bool init(GJSearchObject* search) {
        if (!LevelBrowserLayer::init(search)) return false;
        if (!isSongSearch(search) || m_isOverlay) return true;

        auto const winSize = CCDirector::get()->getWinSize();

        auto menu = CCMenu::create();
        menu->setID("song-filter-menu"_spr);
        // Leave room for the round buttons in the corners on narrow screens
        menu->setContentSize({ std::min(370.f, winSize.width - 130.f), 26.f });
        menu->setAnchorPoint({ .5f, .5f });
        menu->ignoreAnchorPointForPosition(false);
        menu->setPosition(winSize.width / 2, 15.f);
        menu->setLayout(RowLayout::create()->setGap(5.f));

        auto add = [&](char const* text, SEL_MenuHandler callback, int tag = 0) {
            auto spr = ButtonSprite::create(text, "bigFont.fnt", "GJ_button_04.png", .8f);
            spr->setScale(.5f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, callback);
            btn->setTag(tag);
            menu->addChild(btn);
            return spr;
        };

        std::array<std::pair<SearchType, char const*>, 4> sorts {{
            { SearchType::Downloaded, "Downloads" },
            { SearchType::MostLiked, "Likes" },
            { SearchType::Trending, "Trending" },
            { SearchType::Recent, "Recent" },
        }};
        for (auto [type, name] : sorts) {
            auto spr = add(name, menu_selector(SongBrowserHook::onSongSort), static_cast<int>(type));
            m_fields->sorts.emplace_back(type, spr);
        }
        m_fields->rated = add("Rated", menu_selector(SongBrowserHook::onSongRated));
        m_fields->featured = add("Featured", menu_selector(SongBrowserHook::onSongFeatured));
        add("Search", menu_selector(SongBrowserHook::onSongSearch))->updateBGImage("GJ_button_02.png");

        menu->updateLayout();
        this->addChild(menu, 20);
        this->updateSongButtons();
        return true;
    }

    // Runs every time a page is shown, and rebuilds the list along with its title
    void setupLevelBrowser(CCArray* items) {
        LevelBrowserLayer::setupLevelBrowser(items);
        if (!isSongSearch(m_searchObject) || !m_list) return;

        if (auto title = m_list->getChildByType<CCLabelBMFont>(0)) {
            auto song = songs::fromSearch(m_searchObject);
            auto text = song.name.empty() ? fmt::format("Song {}", song.id) : song.name;
            title->setString(text.c_str());
            title->limitLabelWidth(280.f, .8f, .1f);
        }
    }

    void updateSongButtons() {
        auto image = [](bool on) { return on ? "GJ_button_01.png" : "GJ_button_04.png"; };
        for (auto [type, spr] : m_fields->sorts) {
            spr->updateBGImage(image(m_searchObject->m_searchType == type));
        }
        if (auto spr = m_fields->rated) spr->updateBGImage(image(m_searchObject->m_starFilter));
        if (auto spr = m_fields->featured) spr->updateBGImage(image(m_searchObject->m_featuredFilter));
    }

    // Loads the first page again with different filters, keeping everything else
    void reloadSong(SearchType type, bool rated, bool featured) {
        auto old = m_searchObject;
        auto search = GJSearchObject::create(
            type, type == old->m_searchType ? old->m_searchQuery : std::string(),
            old->m_difficulty, old->m_length, 0,
            rated, old->m_uncompletedFilter, featured, old->m_songID, old->m_originalFilter,
            old->m_twoPlayerFilter, old->m_customSongFilter, true, !rated && old->m_noStarFilter,
            old->m_coinsFilter, old->m_epicFilter, old->m_legendaryFilter, old->m_mythicFilter,
            old->m_completedFilter, static_cast<int>(old->m_demonFilter), old->m_folder, old->m_searchMode
        );
        this->loadPage(search);
        this->updateSongButtons();
    }

    void onSongSort(CCObject* sender) {
        auto type = static_cast<SearchType>(sender->getTag());
        if (type == m_searchObject->m_searchType) return;
        this->reloadSong(type, m_searchObject->m_starFilter, m_searchObject->m_featuredFilter);
    }

    void onSongRated(CCObject*) {
        this->reloadSong(m_searchObject->m_searchType, !m_searchObject->m_starFilter, m_searchObject->m_featuredFilter);
    }

    void onSongFeatured(CCObject*) {
        this->reloadSong(m_searchObject->m_searchType, m_searchObject->m_starFilter, !m_searchObject->m_featuredFilter);
    }

    void onSongSearch(CCObject*) {
        SongPicker::create([self = Ref(this)](Song const& song) {
            songs::remember(song);
            self->loadPage(songs::createSearch(song));
            self->updateSongButtons();
        })->show();
    }
};

// Shortcut on the game's own search page
class $modify(SongSearchHook, LevelSearchLayer) {
    static void onModify(auto& self) {
        // Run after Node IDs, if it's installed, so its menu exists
        (void)self.setHookPriorityAfterPost("LevelSearchLayer::init", "geode.node-ids");
    }

    bool init(int type) {
        if (!LevelSearchLayer::init(type)) return false;
        if (type != 0) return true;

        auto spr = ButtonSprite::create("Songs", "bigFont.fnt", "GJ_button_01.png", .8f);
        limitNodeWidth(spr, 40.f, 1.f, .1f);
        auto button = CCMenuItemSpriteExtra::create(
            spr, this, menu_selector(SongSearchHook::onSongSearch)
        );
        button->setID("songs-button"_spr);

        auto menu = this->getChildByID("bottom-left-menu");
        if (menu) {
            menu->addChild(button);
            menu->updateLayout();
        }
        else {
            auto own = CCMenu::create();
            own->setPosition(30.f, 25.f);
            own->addChild(button);
            this->addChild(own, 1);
        }
        return true;
    }

    void onSongSearch(CCObject*) {
        SongPicker::create([](Song const& song) { songs::openLevels(song); })->show();
    }
};

// Songs from levels you play show up under Recent
class $modify(SongHistoryHook, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        if (level) songs::remember(songs::fromLevel(level));
        return true;
    }
};
