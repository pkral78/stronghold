#pragma once

/*
 * SaveSerializer: Headless binary SAVE.000-SAVE.999 serializer/deserializer
 * owned by GameEngine (preserves exact 51,574-byte Stronghold v1.0 layout).
 */

#include <cstddef>

#include "types.hpp"

namespace stronghold {

class BinaryReader;
class GameEngine;

class SaveSerializer {
public:
    explicit SaveSerializer(GameEngine &engine) noexcept
        : engine_(engine)
    {
    }

    SaveSerializer(const SaveSerializer &) = delete;
    SaveSerializer &operator=(const SaveSerializer &) = delete;
    SaveSerializer(SaveSerializer &&) = delete;
    SaveSerializer &operator=(SaveSerializer &&) = delete;

    u8   load_from_fd(int fd);
    u8   load_from_buffer(const u8 *data, size_t len);
    u8   load_slot(u8 slot);
    u8   write_to_fd(int fd);
    u8   write_slot(u8 slot);
    void delete_slot(u8 slot);

private:
    u8   load_impl(BinaryReader &reader);
    void post_load_fixup();

    GameEngine &engine_;
};

} // namespace stronghold
