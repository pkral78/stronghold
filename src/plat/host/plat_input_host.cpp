#include "plat_host.hpp"

namespace stronghold {

namespace {

i16 clamp_i16(i16 val, i16 lo, i16 hi)
{
    if (val < lo) {
        return lo;
    }
    if (val > hi) {
        return hi;
    }
    return val;
}

struct ScopeFlagReset {
    bool &flag;
    ~ScopeFlagReset() noexcept { flag = false; }
};

} // namespace

void HostInput::fire_hook(HostEvent evt)
{
    if (hook_ != nullptr && !in_hook_) {
        in_hook_ = true;
        ScopeFlagReset guard{ in_hook_ };
        hook_->on_host_event(evt);
    }
}

void HostInput::set_hook(IHostHook *hook)
{
    hook_ = hook;
}

void HostInput::push_key(u16 key)
{
    if (key_count_ >= kKeyQueueCap) {
        return;
    }
    key_queue_[key_tail_] = key;
    key_tail_ = (u16)((key_tail_ + 1U) % kKeyQueueCap);
    key_count_++;
}

bool HostInput::kbhit()
{
    if (key_count_ == 0U) {
        fire_hook(HostEvent::KbHit);
    }
    return key_count_ > 0U;
}

u16 HostInput::getkey()
{
    if (key_count_ == 0U) {
        fire_hook(HostEvent::GetKey);
    }
    if (key_count_ == 0U) {
        return 0U;
    }
    u16 key = key_queue_[key_head_];
    key_head_ = (u16)((key_head_ + 1U) % kKeyQueueCap);
    key_count_--;
    return key;
}

bool HostInput::mouse_init()
{
    mouse_active_ = true;
    mouse_x_ = 0;
    mouse_y_ = 0;
    mouse_buttons_ = 0;
    return true;
}

void HostInput::mouse_shutdown()
{
    mouse_active_ = false;
}

u16 HostInput::mouse_poll(i16 &out_x, i16 &out_y)
{
    fire_hook(HostEvent::MousePoll);
    if (!mouse_active_) {
        out_x = 0;
        out_y = 0;
        return 0U;
    }
    out_x = mouse_x_;
    out_y = mouse_y_;
    return (u16)(mouse_buttons_ & 0x0007U);
}

void HostInput::mouse_set_pos(i16 x, i16 y)
{
    mouse_x_ = clamp_i16(x, 0, 319);
    mouse_y_ = clamp_i16(y, 0, 199);
}

void HostInput::set_mouse(i16 x, i16 y, u16 buttons)
{
    mouse_x_ = clamp_i16(x, 0, 319);
    mouse_y_ = clamp_i16(y, 0, 199);
    mouse_buttons_ = (u16)(buttons & 0x0007U);
}

u32 HostInput::ticks()
{
    fire_hook(HostEvent::Ticks);
    return ticks_;
}

void HostInput::advance_ticks(u32 delta)
{
    ticks_ += delta;
}

void HostInput::idle()
{
}

} // namespace stronghold
