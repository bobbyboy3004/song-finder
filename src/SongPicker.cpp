#include "SongPicker.hpp"

using namespace geode::prelude;

namespace {
    constexpr CCSize POPUP_SIZE { 380.f, 280.f };
    constexpr CCSize LIST_SIZE { 340.f, 158.f };
    constexpr float ROW_HEIGHT = 36.f;
    constexpr size_t MAX_ROWS = 100;
}

SongPicker* SongPicker::create(Callback onPick) {
    auto ret = new SongPicker();
    if (ret->init(std::move(onPick))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool SongPicker::init(Callback onPick) {
    if (!Popup::init(POPUP_SIZE)) return false;

    m_onPick = std::move(onPick);
    this->setID("song-picker"_spr);
    this->setTitle("Choose a Song", "bigFont.fnt", .6f, 18.f);

    float const centerX = POPUP_SIZE.width / 2;

    m_input = TextInput::create(LIST_SIZE.width, "Song name, artist or ID");
    m_input->setCommonFilter(CommonFilter::Any);
    m_input->setMaxCharCount(40);
    m_input->setPosition(centerX, POPUP_SIZE.height - 50.f);
    m_input->setCallback([this](std::string const&) { this->refresh(); });
    m_mainLayer->addChild(m_input);

    auto tabs = CCMenu::create();
    tabs->setContentSize({ LIST_SIZE.width, 28.f });
    tabs->setAnchorPoint({ .5f, .5f });
    tabs->ignoreAnchorPointForPosition(false);
    tabs->setPosition(centerX, POPUP_SIZE.height - 83.f);
    tabs->setLayout(RowLayout::create()->setGap(8.f));

    std::array<char const*, 3> names { "Recent", "Saved", "Official" };
    for (int i = 0; i < 3; i++) {
        auto spr = ButtonSprite::create(names[i], "bigFont.fnt", "GJ_button_04.png", .8f);
        spr->setScale(.6f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(SongPicker::onTab));
        btn->setTag(i);
        m_tabSprites[i] = spr;
        tabs->addChild(btn);
    }
    tabs->updateLayout();
    m_mainLayer->addChild(tabs);

    CCPoint const listPos { centerX - LIST_SIZE.width / 2, 20.f };

    auto bg = CCLayerColor::create({ 191, 114, 62, 255 }, LIST_SIZE.width, LIST_SIZE.height);
    bg->setPosition(listPos);
    m_mainLayer->addChild(bg);

    m_list = ScrollLayer::create(LIST_SIZE);
    m_list->setPosition(listPos);
    m_mainLayer->addChild(m_list);

    m_emptyLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_emptyLabel->setAlignment(kCCTextAlignmentCenter);
    m_emptyLabel->setPosition(centerX, listPos.y + LIST_SIZE.height / 2);
    m_mainLayer->addChild(m_emptyLabel, 1);

    this->refresh();
    return true;
}

void SongPicker::onTab(CCObject* sender) {
    m_tab = static_cast<Tab>(sender->getTag());
    m_input->setString("");
    this->refresh();
}

void SongPicker::refresh() {
    auto query = std::string(utils::string::trim(m_input->getString()));
    bool const searching = !query.empty();

    for (size_t i = 0; i < m_tabSprites.size(); i++) {
        bool const selected = !searching && static_cast<size_t>(m_tab) == i;
        m_tabSprites[i]->updateBGImage(selected ? "GJ_button_01.png" : "GJ_button_04.png");
    }

    std::vector<Song> list;
    char const* empty = "";
    if (searching) {
        list = songs::find(query, MAX_ROWS);
        empty = "No songs found.\nTry the song's ID!";
    }
    else switch (m_tab) {
        case Tab::Recent:
            list = songs::recent();
            empty = "No recent songs yet.\nPlay a level first!";
            break;
        case Tab::Downloaded:
            list = songs::downloaded();
            empty = "No saved songs.";
            break;
        case Tab::Official:
            list = songs::allOfficial();
            break;
    }
    if (list.size() > MAX_ROWS) list.resize(MAX_ROWS);

    m_emptyLabel->setString(empty);
    m_emptyLabel->setScale(.45f);
    m_emptyLabel->setVisible(list.empty());

    auto content = m_list->m_contentLayer;
    content->removeAllChildren();

    float const height = std::max(LIST_SIZE.height, ROW_HEIGHT * list.size());
    content->setContentSize({ LIST_SIZE.width, height });
    for (size_t i = 0; i < list.size(); i++) {
        auto row = this->createRow(list[i], i % 2 == 0);
        row->setPosition(0.f, height - ROW_HEIGHT * (i + 1));
        content->addChild(row);
    }
    m_list->scrollToTop();
}

CCNode* SongPicker::createRow(Song const& song, bool dark) {
    auto row = CCNode::create();
    row->setContentSize({ LIST_SIZE.width, ROW_HEIGHT });

    ccColor4B const color = dark ? ccColor4B { 161, 88, 44, 255 } : ccColor4B { 194, 114, 62, 255 };
    row->addChild(CCLayerColor::create(color, LIST_SIZE.width, ROW_HEIGHT));

    // The whole row can be tapped, so everything on it lives inside the button
    auto face = CCNode::create();
    face->setContentSize(row->getContentSize());
    face->setAnchorPoint({ .5f, .5f });

    auto name = CCLabelBMFont::create(
        song.name.empty() ? fmt::format("Song {}", song.id).c_str() : song.name.c_str(),
        "bigFont.fnt"
    );
    name->setAnchorPoint({ 0.f, .5f });
    name->limitLabelWidth(270.f, .5f, .1f);
    name->setPosition(10.f, 24.f);
    face->addChild(name);

    std::string detail = song.artist;
    if (!song.official) {
        if (!detail.empty()) detail += "  -  ";
        detail += fmt::format("ID {}", song.id);
    }
    auto artist = CCLabelBMFont::create(detail.c_str(), "goldFont.fnt");
    artist->setAnchorPoint({ 0.f, .5f });
    artist->limitLabelWidth(270.f, .45f, .1f);
    artist->setPosition(10.f, 10.f);
    face->addChild(artist);

    if (auto icon = CCSprite::createWithSpriteFrameName("gj_findBtn_001.png")) {
        limitNodeHeight(icon, 24.f, 1.f, .1f);
        icon->setPosition({ LIST_SIZE.width - 24.f, ROW_HEIGHT / 2 });
        face->addChild(icon);
    }

    auto button = Button::createWithNode(face, [this, song](Button*) {
        // Closing destroys this popup, so finish up on the next frame
        Loader::get()->queueInMainThread([self = Ref(this), song] {
            if (!self->getParent()) return;
            auto onPick = std::move(self->m_onPick);
            self->onClose(nullptr);
            if (onPick) onPick(song);
        });
    });
    button->setAnimationType(Button::AnimationType::None);
    button->setSwallowTouches(false);
    button->setDragCancelDistance(8.f);
    button->setPosition(row->getContentSize() / 2);
    row->addChild(button);
    return row;
}
