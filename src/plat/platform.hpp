#pragma once

#include "plat_audio.hpp"
#include "plat_fs.hpp"
#include "plat_input.hpp"
#include "plat_video.hpp"

namespace stronghold {

struct Platform {
    IVideo      &video;
    IInput      &input;
    IFileSystem &fs;
    IAudio      &audio;
};

} // namespace stronghold
