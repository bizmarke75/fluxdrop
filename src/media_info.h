#pragma once

#include "common.h"

namespace flux {

// Ultra-lightweight, zero-dependency Windows Now-Playing track detector
// Detects active track titles from Spotify, YouTube Music, VLC, foobar2000, MusicBee, Winamp, Tidal, etc.
class MediaInfoWatcher {
public:
    // Poll every ~1.5s; returns true if the track title changed
    bool Poll(float dt, std::string& outTrackTitle);
    const std::string& GetCurrentTrack() const { return currentTrack_; }

private:
    float pollTimer_ = 0.0f;
    std::string currentTrack_;
};

} // namespace flux
