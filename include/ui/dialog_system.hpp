#pragma once

/*
 * dialog_system.hpp: Modal dialogs, text/number input, system menu, save/load
 *                    manager, message delay configurator & sparkle save-under.
 */

#include "types.hpp"
#include "asset_store.hpp"

namespace stronghold {

class UiController;

class DialogSystem {
public:
    explicit DialogSystem(UiController &ui) noexcept
        : ui_(ui)
    {
    }

    ~DialogSystem() = default;

    DialogSystem(const DialogSystem &) = delete;
    DialogSystem &operator=(const DialogSystem &) = delete;
    DialogSystem(DialogSystem &&) = delete;
    DialogSystem &operator=(DialogSystem &&) = delete;

    u16   poll_input();
    void  draw_sparkle();
    u8    hit_test(const char *const *items, i16 count, i16 offset);
    void  clear();
    void  draw_input_line(void *bg, const char *text, u16 *cursor_x, i16 row);
    void  draw_items(const char *const *items, i16 count);
    u8    run_menu(const char *title, const char *const *items, i16 count, u8 init_sel);
    char *prompt_text(const char *title, i16 row, char *initial_buf);
    u8    run_menu_1(const char *title, const char *const *items, i16 count);
    void  write_line(int fd, const char *str);
    char *read_line(int fd);
    i16   load_save_list(char **list);
    void  write_save_list(const char *const *list, u16 count);
    void  free_save_list(char **list, u16 count);
    void  change_msg_delay();
    void  clear_msg_bar();
    void  draw_cancel_bar();
    void  run_system_menu();
    void  new_world();
    static i16 parse_digits(const char *str);
    i16   prompt_num(const char *title, i16 row);

    u8  *sparkle_save_buf() const noexcept { return sparkle_save_buf_.get(); }
    void set_sparkle_save_buf(u8 *ptr) noexcept;
    void clear_sparkle_save_buf() noexcept { sparkle_save_buf_.reset(); }

    u8 dialog_cancelled = 0U;
    u8 sparkle_tick     = 0U;

private:
    void flash_item(const char *const *items, i16 row, i16 offset);

    UiController       &ui_;
    ScopedAssetPtr<u8>  sparkle_save_buf_{};
};

} // namespace stronghold
