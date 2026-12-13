#pragma once

/*
 * highscores_view.hpp: Great Achievements / High Score board (`high.txt`).
 */

#include "types.hpp"

namespace stronghold {

class UiController;

class HighScoresView {
public:
    explicit HighScoresView(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~HighScoresView() = default;

    HighScoresView(const HighScoresView &) = delete;
    HighScoresView &operator=(const HighScoresView &) = delete;
    HighScoresView(HighScoresView &&) = delete;
    HighScoresView &operator=(HighScoresView &&) = delete;

    void load(char **list);
    void save(char **list);
    void free_list(char **list);
    void show();
    u8   compare(u8 *a, u8 *b);
    void record();

private:
    UiController &ui_;
};

} // namespace stronghold
