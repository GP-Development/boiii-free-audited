#pragma once

#include <std_include.hpp>

namespace gpu {
int get_preference();
void set_preference(int preference);
void check_device(ID3D11Device *device);
// Only call this on the main pipeline
bool on_main_menu();
} // namespace gpu
