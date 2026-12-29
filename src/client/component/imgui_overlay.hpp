#pragma once
#include <functional>
#include <string>

#include <d3d11.h>

namespace imgui_overlay {
void show_confirmation(const std::string &title, const std::string &message,
                       std::function<void()> on_yes,
                       std::function<void()> on_no = {});
bool confirmation_active();

// Runs `task` once on the thread that draws, right before a frame is shown. At
// most one task runs per frame.
void run_on_present(std::function<void(ID3D11DeviceContext *)> task);
} // namespace imgui_overlay
