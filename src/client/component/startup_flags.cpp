#include <std_include.hpp>

#include "dvars.hpp"
#include "scheduler.hpp"

#include <game/utils.hpp>
#include <loader/component_loader.hpp>

#include <utils/flags.hpp>

namespace startup_flags {
namespace {
void apply_startup_flags() {
  if (utils::flags::has_flag("borderless")) {
    dvars::override_for_session(*game::r_fullscreen, 2);
  } else if (utils::flags::has_flag("windowed")) {
    dvars::override_for_session(*game::r_fullscreen, false);
  }

  if (utils::flags::has_flag("safe")) {
    dvars::override_for_session(*game::r_fullscreen, false);
    dvars::override_for_session(*game::r_vsync, false);
  }
}
} // namespace

class component final : public client_component {
  DEFINE_COMPONENT_NAME("startup_flags");

public:
  void post_unpack() override {
    // Schedule after dvars are loaded from config so we can override them
    scheduler::once(apply_startup_flags, scheduler::pipeline::dvars_loaded);
  }
};
} // namespace startup_flags

REGISTER_COMPONENT(startup_flags::component)
