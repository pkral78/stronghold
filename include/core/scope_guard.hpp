#pragma once

/*
 * Generic RAII scope-exit guard (ScopeExit<Fn> + make_scope_exit).
 */

#include <type_traits>
#include <utility>

namespace stronghold {

template <typename Fn>
class [[nodiscard]] ScopeExit {
public:
    explicit ScopeExit(Fn &&fn) noexcept(std::is_nothrow_move_constructible_v<Fn>)
        : fn_(std::move(fn))
        , active_(true)
    {
    }

    explicit ScopeExit(const Fn &fn) noexcept(std::is_nothrow_copy_constructible_v<Fn>)
        : fn_(fn)
        , active_(true)
    {
    }

    ScopeExit(ScopeExit &&other) noexcept(std::is_nothrow_move_constructible_v<Fn>)
        : fn_(std::move(other.fn_))
        , active_(other.active_)
    {
        other.active_ = false;
    }

    ~ScopeExit() noexcept
    {
        if (active_) {
            fn_();
        }
    }

    ScopeExit(const ScopeExit &) = delete;
    ScopeExit &operator=(const ScopeExit &) = delete;
    ScopeExit &operator=(ScopeExit &&) = delete;

    void release() noexcept
    {
        active_ = false;
    }

    [[nodiscard]] bool active() const noexcept
    {
        return active_;
    }

private:
    Fn   fn_;
    bool active_;
};

template <typename Fn>
[[nodiscard]] ScopeExit<std::decay_t<Fn>> make_scope_exit(Fn &&fn) noexcept(
    std::is_nothrow_constructible_v<std::decay_t<Fn>, Fn>)
{
    return ScopeExit<std::decay_t<Fn>>(std::forward<Fn>(fn));
}

} // namespace stronghold
