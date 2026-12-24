#include "Songs.hpp"

#include <algorithm>
#include <unordered_set>

using namespace geode::prelude;

namespace {
    constexpr size_t MAX_RECENT = 50;
    constexpr int OFFICIAL_TRACKS = 22; // Stereo Madness to Dash
    constexpr auto RECENT_KEY = "recent-songs";

    Song fromInfo(SongInfoObject* info) {
        return { info->m_songID, false, info->m_songName, info->m_artistName };
    }

    std::string lower(std::string text) {
        for (auto& c : text) {
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        }
        return text;
    }

    void addFromArray(std::vector<Song>& out, CCArray* array) {
        if (!array) return;
        for (auto info : CCArrayExt<SongInfoObject*>(array)) {
            if (info && info->m_songID > 0) out.push_back(fromInfo(info));
        }
    }

    std::vector<Song> loadRecent() {
        std::vector<Song> out;
        auto saved = Mod::get()->getSavedValue<matjson::Value>(RECENT_KEY);
        if (!saved.isArray()) return out;
        for (auto const& item : saved) {
            Song song {
                static_cast<int>(item["id"].asInt().unwrapOr(0)),
                item["official"].asBool().unwrapOr(false),
                item["name"].asString().unwrapOr(""),
                item["artist"].asString().unwrapOr("")
            };
            if (song.isValid()) out.push_back(std::move(song));
        }
        return out;
    }
}

Song songs::custom(int id) {
    if (id > 0) {
        if (auto info = MusicDownloadManager::sharedState()->getSongInfoObject(id)) {
            if (!info->m_songName.empty()) {
                Song song = fromInfo(info);
                song.id = id;
                return song;
            }
        }
    }
    return { id, false, "", "" };
}

Song songs::official(int track) {
    if (track < 0) return { -1, true, "", "" };
    return {
        track, true,
        LevelTools::getAudioTitle(track),
        LevelTools::nameForArtist(LevelTools::artistForAudio(track))
    };
}

Song songs::fromLevel(GJGameLevel* level) {
    return level->m_songID > 0 ? custom(level->m_songID) : official(level->m_audioTrack);
}

Song songs::fromSearch(GJSearchObject* search) {
    // The servers count official songs from 1, the game counts them from 0
    auto song = search->m_customSongFilter
        ? custom(search->m_songID)
        : official(search->m_songID - 1);

    if (song.name.empty()) {
        for (auto& saved : loadRecent()) {
            if (saved.isSame(song)) return saved;
        }
    }
    return song;
}

std::vector<Song> songs::recent() {
    auto out = loadRecent();

    // Refresh names that weren't known yet when the song was saved
    for (auto& song : out) {
        if (!song.official && song.name.empty()) song = custom(song.id);
    }

    // The game keeps its own list of songs picked for levels
    for (int id : MusicDownloadManager::sharedState()->m_recentSongs) {
        if (id <= 0) continue;
        auto song = custom(id);
        if (std::ranges::none_of(out, [&](auto& s) { return s.isSame(song); })) {
            out.push_back(std::move(song));
        }
    }
    return out;
}

std::vector<Song> songs::downloaded() {
    std::vector<Song> out;
    addFromArray(out, MusicDownloadManager::sharedState()->getDownloadedSongs());
    return out;
}

std::vector<Song> songs::allOfficial() {
    std::vector<Song> out;
    for (int i = 0; i < OFFICIAL_TRACKS; i++) out.push_back(official(i));
    return out;
}

std::vector<Song> songs::find(std::string const& query, size_t limit) {
    auto needle = lower(query);
    int id = utils::numFromString<int>(query).unwrapOr(0);

    auto mdm = MusicDownloadManager::sharedState();
    auto pool = recent();
    for (auto& song : allOfficial()) pool.push_back(std::move(song));
    addFromArray(pool, mdm->getAllSongs());
    // Null until the Music Library has loaded
    if (mdm->m_musicObjects) addFromArray(pool, mdm->getAllMusicObjects(GJSongType::Music));

    std::vector<Song> out;
    std::unordered_set<int> seen;
    auto add = [&](Song song) {
        // Official songs get negative keys so they can't clash with custom IDs
        if (!seen.insert(song.official ? -song.id - 1 : song.id).second) return;
        out.push_back(std::move(song));
    };

    // A typed ID always works, even for songs the game has never seen
    if (id > 0) add(custom(id));

    for (auto& song : pool) {
        if (out.size() >= limit) break;
        if (
            lower(song.name).find(needle) != std::string::npos ||
            lower(song.artist).find(needle) != std::string::npos
        ) {
            add(std::move(song));
        }
    }
    return out;
}

void songs::remember(Song song) {
    if (!song.isValid()) return;

    auto list = loadRecent();
    for (auto& old : list) {
        if (old.isSame(song) && song.name.empty()) song = old;
    }
    std::erase_if(list, [&](auto& s) { return s.isSame(song); });
    list.insert(list.begin(), std::move(song));
    if (list.size() > MAX_RECENT) list.resize(MAX_RECENT);

    auto json = matjson::Value::array();
    for (auto& s : list) {
        auto item = matjson::Value::object();
        item["id"] = s.id;
        item["official"] = s.official;
        item["name"] = s.name;
        item["artist"] = s.artist;
        json.push(std::move(item));
    }
    Mod::get()->setSavedValue<matjson::Value>(RECENT_KEY, json);
}

GJSearchObject* songs::createSearch(Song const& song) {
    auto sort = Mod::get()->getSettingValue<std::string>("default-sort");
    auto type = SearchType::Downloaded;
    if (sort == "Likes") type = SearchType::MostLiked;
    else if (sort == "Trending") type = SearchType::Trending;
    else if (sort == "Recent") type = SearchType::Recent;

    auto search = GJSearchObject::create(type);
    search->m_songFilter = true;
    search->m_customSongFilter = !song.official;
    search->m_songID = song.official ? song.id + 1 : song.id;
    search->m_starFilter = Mod::get()->getSettingValue<bool>("default-rated");
    return search;
}

void songs::openLevels(Song const& song) {
    if (!song.isValid() || !canOpenLevels()) return;
    remember(song);
    auto scene = LevelBrowserLayer::scene(createSearch(song));
    CCDirector::get()->pushScene(CCTransitionFade::create(.5f, scene));
}

bool songs::canOpenLevels() {
    return !PlayLayer::get() && !LevelEditorLayer::get();
}
