#pragma once

#include <Geode/Geode.hpp>

#include <string>
#include <vector>

// A song that levels can be searched by.
struct Song {
    // Custom songs: the Newgrounds / Music Library ID.
    // Official songs: the track index, where Stereo Madness is 0.
    int id = 0;
    bool official = false;
    std::string name;
    std::string artist;

    bool isSame(Song const& other) const {
        return id == other.id && official == other.official;
    }
    bool isValid() const {
        return official ? id >= 0 : id > 0;
    }
};

namespace songs {
    // Builds a Song, filling in the name and artist if the game knows them.
    Song custom(int id);
    Song official(int track);
    Song fromLevel(GJGameLevel* level);
    Song fromSearch(GJSearchObject* search);

    std::vector<Song> recent();
    std::vector<Song> downloaded();
    std::vector<Song> allOfficial();

    // Searches every song the game knows about by name, artist or ID.
    std::vector<Song> find(std::string const& query, size_t limit);

    // Moves a song to the top of the recent list.
    void remember(Song song);

    GJSearchObject* createSearch(Song const& song);

    // Opens the level list for a song.
    void openLevels(Song const& song);

    // False while playing or editing, where leaving could lose progress.
    bool canOpenLevels();
}
