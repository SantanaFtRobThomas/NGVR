#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

namespace ngvr::gamefont
{
    // loose files under Data come before Fallout4 - Interface.ba2, as the game prefers them
    std::vector<std::uint8_t> Load(std::string_view a_name);
}
