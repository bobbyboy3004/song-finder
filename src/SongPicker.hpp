#pragma once

#include "Songs.hpp"

#include <array>

// The popup with the search bar and the list of songs.
class SongPicker : public geode::Popup {
public:
    using Callback = geode::Function<void(Song const&)>;

    static SongPicker* create(Callback onPick);

protected:
    enum class Tab { Recent, Downloaded, Official };

    Callback m_onPick;
    Tab m_tab = Tab::Recent;
    geode::TextInput* m_input = nullptr;
    geode::ScrollLayer* m_list = nullptr;
    cocos2d::CCLabelBMFont* m_emptyLabel = nullptr;
    std::array<ButtonSprite*, 3> m_tabSprites {};

    bool init(Callback onPick);
    void onTab(cocos2d::CCObject* sender);
    void refresh();
    cocos2d::CCNode* createRow(Song const& song, bool dark);
};
