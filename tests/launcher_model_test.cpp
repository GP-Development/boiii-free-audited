// Run from the repository root, with the rapidjson submodule checked out. The
// second command tests the launcher of boiii-client.exe:
// clang-format off
// g++ -std=c++20 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc/client -Isrc/common -isystem deps/rapidjson/include tests/launcher_model_test.cpp -o /tmp/launcher_model_test && /tmp/launcher_model_test
// g++ -DBOIII_GUEST -std=c++20 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc/client -Isrc/common -isystem deps/rapidjson/include tests/launcher_model_test.cpp -o /tmp/launcher_model_guest_test && /tmp/launcher_model_guest_test
// clang-format on

#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "launcher/launcher_model.hpp"
#include "utils/property_value.hpp"

using namespace launcher;

namespace {
option_set options(const std::initializer_list<option> ids) {
  option_set result;
  for (const option id : ids) {
    set_option(result, id, true);
  }
  return result;
}

void test_options() {
  for (size_t i = 0; i < LAUNCH_OPTIONS.size(); ++i) {
    assert(static_cast<size_t>(LAUNCH_OPTIONS[i].id) == i);
  }

  assert(parse_options("").none());
  assert(parse_options("nouiscripts  safe") ==
         options({option::nouiscripts, option::safe}));
  // Window modes are no longer launcher options, so saved ones are dropped
  assert(parse_options("windowed borderless").none());

  // Anything outside the list is dropped, however it is written
  assert(parse_options("unsafe-lua noplugins plugins update noupdate beta "
                       "norelaunch master-servers headless dedicated dump "
                       "scriptdata-path=C:\\ +exec +set safe\t \"safe\" "
                       "-safe SAFE nosteam")
             .none());

  option_set all;
  all.set();
  assert(parse_options(format_options(all)) == all);
}

// On unless it was switched off, also with settings from older versions
void test_saved_options() {
  const option_set defaults = options({option::allow_no_steam});
  assert(parse_saved_options("") == defaults);
  assert(parse_saved_options("nouiscripts safe") ==
         options({option::nouiscripts, option::safe, option::allow_no_steam}));
  assert(parse_saved_options("allow-no-steam") == defaults);
  assert(parse_saved_options("not-steam-required") == defaults);

  assert(format_saved_options(defaults) == "allow-no-steam");
  assert(format_saved_options({}) == "steam-required");
  assert(parse_saved_options("steam-required").none());
  const option_set off = options({option::safe, option::keep_launcher});
  assert(format_saved_options(off) == "safe keep-launcher steam-required");
  assert(parse_saved_options(format_saved_options(off)) == off);

  // Switched off in the window beats typed, and the saved word stays inside
  assert(build_command_line(L"C:\\boiii.exe", {L"-allow-no-steam"}, off) ==
         L"\"C:\\boiii.exe\" -launch -safe");
  assert(build_command_line(L"C:\\boiii.exe", {}, defaults) ==
         L"\"C:\\boiii.exe\" -launch -allow-no-steam");
}

// Settings files from older versions can still name options that are no longer
// in the launcher. They are dropped, and everything else is kept.
void test_removed_options() {
  constexpr std::string_view REMOVED[] = {
      "nointro", "nocinematics", "nc", "noforestcinematic", "ultrawide", "uw"};
  for (const std::string_view name : REMOVED) {
    assert(!find_option(name));
    assert(parse_options(name).none());
  }

  const option_set kept =
      options({option::nouiscripts, option::safe, option::keep_launcher});
  const option_set loaded = parse_saved_options(
      "nointro nouiscripts nocinematics safe noforestcinematic ultrawide "
      "keep-launcher steam-required");
  assert(loaded == kept);
  assert(format_saved_options(loaded) ==
         "nouiscripts safe keep-launcher steam-required");

  // The launcher leaves them alone, so what was typed reaches the restarted
  // game, short forms too
  constexpr const wchar_t *TYPED[] = {
      L"-nointro", L"--nointro", L"-nc",         L"-nocinematics",
      L"-u",       L"-uw",       L"--ultrawide", L"-noforestcinematic"};
  for (const wchar_t *argument : TYPED) {
    assert(!is_launcher_argument(argument));
    assert(build_command_line(L"C:\\boiii.exe", {argument}, {}) ==
           L"\"C:\\boiii.exe\" " + std::wstring{argument} + L" -launch");
  }
}

void test_command_line() {
  assert(quote_process_argument(L"+set") == L"+set");
  assert(quote_process_argument(L"") == L"\"\"");
  assert(quote_process_argument(L"a b") == L"\"a b\"");
  assert(quote_process_argument(L"a \"b\\") == L"\"a \\\"b\\\\\"");
  assert(quote_process_argument(L"c:\\a b\\") == L"\"c:\\a b\\\\\"");

  assert(is_launcher_argument(L"-launch"));
  // Neither edition passes these on as they were typed. boiii.exe adds them
  // back if they are chosen in the window.
  assert(is_launcher_argument(L"-console"));
  assert(is_launcher_argument(L"-noconsole"));
  assert(is_launcher_argument(L"-fulllogs"));
  assert(is_launcher_argument(L"--cheats"));
  assert(is_launcher_argument(L"-enable-cheats"));
  assert(is_launcher_argument(L"-c"));
  assert(!is_launcher_argument(L"launch"));
  assert(!is_launcher_argument(L"---launch"));
  assert(!is_launcher_argument(L"--"));
  assert(!is_launcher_argument(L"-alias"));
  assert(!is_launcher_argument(L"-nointr\u014D"));
  assert(!is_launcher_argument(L"-windowed"));
  assert(!is_launcher_argument(L"-borderless"));

  // An option that was on the command line but is now off must not come back,
  // and one that is still on must appear once: argparse rejects duplicates
  assert(build_command_line(L"C:\\Black Ops III\\boiii.exe",
                            {L"+set", L"fs_game", L"my mod", L"-windowed",
                             L"--safe", L"-nouiscripts", L"-launch", L"-alias"},
                            options({option::safe, option::keep_launcher})) ==
         L"\"C:\\Black Ops III\\boiii.exe\" +set fs_game \"my mod\" -windowed "
         L"-alias "
         L"-launch -safe");
}

#ifdef BOIII_GUEST
// boiii-client.exe: cheat and console options can't be chosen, loaded or passed
// on, whatever is saved or typed
void test_edition() {
  static_assert(edition::IS_GUEST);
  constexpr std::string_view REMOVED[] = {"cheats", "enable-cheats", "console",
                                          "noconsole", "fulllogs"};
  assert(LAUNCH_OPTIONS.size() == 4);
  for (const std::string_view name : REMOVED) {
    assert(!find_option(name));
    assert(parse_options(name).none());
  }

  // Options saved by boiii.exe, if they ever ended up here
  const option_set loaded =
      parse_options("safe noconsole fulllogs console cheats enable-cheats");
  assert(loaded == options({option::safe}));
  assert(format_options(loaded) == "safe");

  // Every option at once still passes on none of them
  option_set all;
  all.set();
  assert(format_options(all) ==
         "nouiscripts safe allow-no-steam keep-launcher");
  assert(build_command_line(
             L"C:\\boiii-client.exe",
             {L"-c", L"-cheats", L"--cheats", L"-enable-cheats", L"-cheats=1",
              L"--enable-cheats", L"-console", L"--console", L"-noconsole",
              L"-fulllogs", L"-nologs", L"-headless", L"-dedicated",
              L"--dedicated", L"+set", L"name", L"cheats", L"-alias"},
             all) ==
         L"\"C:\\boiii-client.exe\" +set name cheats -alias -launch "
         L"-nouiscripts -safe -allow-no-steam");

  // boiii.exe saves under another name, so its choices are never overwritten
  assert(SAVED_OPTIONS_NAME == "clientLaunchOptions");
}
#else
// boiii.exe keeps every option, and saves them where it always did
void test_edition() {
  static_assert(!edition::IS_GUEST);
  static_assert(edition::REMOVED_OPTIONS.empty());
  assert(LAUNCH_OPTIONS.size() == 8);
  assert(SAVED_OPTIONS_NAME == "launchOptions");
  const option_set advanced = options(
      {option::noconsole, option::fulllogs, option::console, option::cheats});
  assert(parse_options("noconsole fulllogs console cheats") == advanced);
  assert(parse_options("enable-cheats") == options({option::cheats}));
  assert(format_options(advanced) == "noconsole fulllogs console cheats");

  assert(
      build_command_line(L"C:\\boiii.exe",
                         {L"--cheats", L"-nologs", L"-headless", L"-dedicated"},
                         advanced) ==
      L"\"C:\\boiii.exe\" -nologs -headless -dedicated -launch -noconsole "
      L"-fulllogs -console -cheats");
  assert(build_command_line(L"C:\\boiii.exe", {L"-cheats", L"-console"}, {}) ==
         L"\"C:\\boiii.exe\" -launch");
}
#endif

void test_text() {
  assert(sanitize_player_name("  Bob \x01\xC3\xA9 ") == "Bob");
  assert(sanitize_player_name("ABCDEFGHIJKLMNOPQRST") == "ABCDEFGHIJKLMNOP");
  assert(sanitize_player_name("ABCDEFGHIJKLMNO PQ") == "ABCDEFGHIJKLMNO");
  assert(sanitize_player_name(" \n").empty());
  assert(validate_player_name(" Bob ^1 ") == "Bob ^1");
  for (const char *invalid :
       {"", "  ", "Zo\xC3\xAB", "a\nb", "ABCDEFGHIJKLMNOPQ"}) {
    assert(!validate_player_name(invalid));
  }

  assert(sanitize_display_text("^1Red ^7map", 100) == "Red map");
  assert(sanitize_display_text("<b>&amp;</b>", 100) == "<b>&amp;</b>");
  assert(sanitize_display_text(std::string_view("a\0b\x1B[2J\x7F", 8), 100) ==
         "ab[2J");
  assert(sanitize_display_text("a\r\nb", 100) == "a  b");
  // Right-to-left override, zero width space, byte order mark, C1 control
  assert(
      sanitize_display_text("x\xE2\x80\xAEy\xE2\x80\x8Bz\xEF\xBB\xBF\xC2\x85!",
                            100) == "xyz!");
  assert(sanitize_display_text("\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x8E\xAE", 100) ==
         "\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x8E\xAE");
  assert(sanitize_display_text("\xC3\xA9\xC3\xA9\xC3\xA9", 2) ==
         "\xC3\xA9\xC3\xA9...");
  assert(sanitize_display_text("abc", 3) == "abc");
  // Overlong slash, surrogate, truncated, stray and too large
  for (const char *invalid :
       {"\xC0\xAF", "\xED\xA0\x80", "\xE2\x82", "\x80", "\xF5\x80\x80\x80"}) {
    const std::string shown = sanitize_display_text(invalid, 100);
    assert(shown.starts_with("\xEF\xBF\xBD"));
    std::string_view rest = shown;
    while (!rest.empty()) {
      assert(next_code_point(rest) == 0xFFFD);
    }
  }
}

void test_limit_characters() {
  assert(limit_characters("abc", 3) == "abc");
  assert(limit_characters("abcd", 3) == "abc");
  assert(limit_characters("", 3).empty());
  assert(limit_characters("abc", 0).empty());
  assert(limit_characters("\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x8E\xAE", 2) ==
         "\xC3\xA9\xE4\xB8\xAD");
  // Invalid input still ends
  assert(limit_characters("\x80\x80\x80", 2) == "\x80\x80");
}

appearance stored_appearance(const char *json) {
  rapidjson::Document document;
  document.Parse(json);
  assert(!document.HasParseError());
  return parse_appearance(
      utils::properties::find_text(document, "launcherTheme"),
      utils::properties::find_text(document, "launcherEffects"));
}

void test_appearance() {
  const auto is = [](const appearance &value, const theme colors,
                     const bool effects) {
    return value.colors == colors && value.effects == effects;
  };
  assert(is(parse_appearance({}, {}), theme::orange, true));
  for (const theme colors : {theme::orange, theme::green, theme::amber}) {
    for (const bool effects : {true, false}) {
      assert(is(parse_appearance(std::string{theme_name(colors)},
                                 std::string{effects_name(effects)}),
                colors, effects));
    }
  }

  assert(is(
      stored_appearance(R"({"launcherTheme":"amber","launcherEffects":"off"})"),
      theme::amber, false));
  // Saved before orange existed, so it was chosen and stays
  assert(is(stored_appearance(R"({"launcherTheme":"green"})"), theme::green,
            true));
  // Unknown values and wrong types give the defaults
  for (const char *json :
       {"{}", "[]", "null", "5", R"(["launcherTheme","amber"])",
        R"({"launcherTheme":"AMBER","launcherEffects":"OFF"})",
        R"({"launcherTheme":"amber ","launcherEffects":""})",
        R"({"launcherTheme":"%s%n","launcherEffects":"0"})",
        R"({"launcherTheme":1,"launcherEffects":0})",
        R"({"launcherTheme":true,"launcherEffects":false})",
        R"({"launcherTheme":null,"launcherEffects":null})",
        R"({"launcherTheme":["amber"],"launcherEffects":{"off":"off"}})"}) {
    assert(is(stored_appearance(json), theme::orange, true));
  }
  // One bad value doesn't affect the other
  assert(is(
      stored_appearance(R"({"launcherTheme":"amber","launcherEffects":false})"),
      theme::amber, true));
}

void write(const std::filesystem::path &file, const std::string &data) {
  std::filesystem::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << data;
}

void test_installed_items() {
  const std::filesystem::path root =
      std::filesystem::temp_directory_path() / "boiii_launcher_model_test";
  std::filesystem::remove_all(root);
  const std::filesystem::path usermaps = root / "usermaps";
  const std::filesystem::path mods = root / "mods";
  const std::filesystem::path steam = root / "311210";
  const std::filesystem::path zone = root / "zone";

  write(usermaps / "zm_titled" / "zone" / "workshop.json",
        R"({"Title":"^2beta\u202E\u0000 map","Type":"mod"})");
  write(usermaps / "zm_plain" / "zone" / "zm_plain.ff", "x");
  write(usermaps / "not_a_map" / "readme.txt", "x");
  write(usermaps / "file.ff", "x");
  write(mods / "nested" / "workshop.json", std::string(200000, '['));
  write(mods / "nested" / "zone" / "core_mod.ff", "x");
  write(mods / "huge" / "workshop.json",
        R"({"Title":")" + std::string(300 * 1024, 'a') + "\"}");
  write(mods / "wrong_types" / "workshop.json", R"({"Title":5,"Type":[]})");
  write(steam / "100" / "zm_a.ff", "x");
  write(steam / "200" / "zm_mod.ff", "x");
  write(steam / "200" / "zm_extra.ff", "x");
  write(steam / "300" / "workshop.json", R"({"Title":"Alpha","Type":"Map"})");

  write(zone / "zm_zod.ff", "x");
  write(zone / "zm_asylum.ff", "x");
  write(zone / "mp_array.ff", "x");
  // Not maps of their own, unknown, or not a file
  write(zone / "zm_zod_patch.ff", "x");
  write(zone / "en_zm_castle.ff", "x");
  write(zone / "zm_unknown.ff", "x");
  write(zone / "zm_moon.ff" / "x", "x");

  const std::vector<installed_item> items =
      list_installed_items(usermaps, mods, steam, zone);
  std::string summary;
  for (const installed_item &item : items) {
    summary += item.name + (item.is_map ? " map" : " mod") +
               (item.source == item_source::steam      ? " steam"
                : item.source == item_source::official ? " official"
                                                       : "") +
               ";";
  }
  assert(summary ==
         "100 map steam;200 mod steam;Alpha map steam;beta map map;"
         "nested mod;wrong_types mod;zm_plain map;mp_array map official;"
         "Shadows of Evil map official;"
         "Verr\xC3\xBC"
         "ckt map official;");
  assert(items.back().folder == "zm_asylum");
  assert(items.back().preview ==
         (preview_file{OFFICIAL_PREVIEWS_FOLDER, "zm_asylum"}));
  assert(items.front().preview == (preview_file{"previews_steam", "100"}));
  // Every official name must be usable as a preview file name
  for (const official_map &map : OFFICIAL_MAPS) {
    assert(utils::content_id::is_valid(map.file));
  }

  assert(list_installed_items(root / "none", {}, {}, {}).empty());
  std::filesystem::remove_all(root);
}
void test_preview_files() {
  const std::filesystem::path root = "somewhere";
  const std::filesystem::path steam = root / "content" / "311210";
  const auto file = [](const std::string_view folder, const std::string &name) {
    return std::optional(preview_file{folder, name});
  };
  // The same name in every place, without sharing a file
  assert(find_preview_file(steam / "456") == file("previews_steam", "456"));
  assert(find_preview_file(root / "mods" / "456") ==
         file("previews_mods", "456"));
  assert(find_preview_file(root / "usermaps" / "456") ==
         file("previews_usermaps", "456"));
  assert(find_preview_file(root / "usermaps" / "My map-1.2") ==
         file("previews_usermaps", "My map-1.2"));

  // Not an item, or not one of Steam's numbers
  assert(!find_preview_file(root / "other" / "456"));
  assert(!find_preview_file("456"));
  assert(!find_preview_file(""));
  assert(!find_preview_file(root / "mods" / ""));
  assert(!find_preview_file(steam / "zm_id"));
  assert(!find_preview_file(steam / "4 5"));

  // Names that could leave the cache folder or open something else
  for (const char *name : {"..", ".", "NUL", "com1.x", "a ", "a.", "%s%n##",
                           "C:x", "\xC3\xA9", " a"}) {
    assert(!find_preview_file(root / "mods" / name));
  }
  assert(find_preview_file(root / "mods" / std::string(63, 'a')));
  assert(!find_preview_file(root / "mods" / std::string(64, 'a')));

  // What workshop.json says doesn't matter
  const std::filesystem::path disk =
      std::filesystem::temp_directory_path() / "boiii_launcher_preview_test";
  std::filesystem::remove_all(disk);
  const std::string claims_456 =
      R"({"Title":"a","Description":"b","FolderName":"c","PublisherID":"456"})";
  write(disk / "mods" / "copycat" / "zone" / "workshop.json", claims_456);
  write(disk / "311210" / "789" / "workshop.json", claims_456);
  const std::vector<installed_item> items = list_installed_items(
      disk / "usermaps", disk / "mods", disk / "311210", disk / "zone");
  assert(items.size() == 2);
  assert(items[0].preview == file("previews_mods", "copycat"));
  assert(items[1].preview == file("previews_steam", "789"));
  std::filesystem::remove_all(disk);
}

void test_preview_ids() {
  const preview_file mod{"previews_mods", "copycat"};
  const preview_file map{"previews_usermaps", "zm_map"};
  const preview_file steam{"previews_steam", "456"};
  const preview_file other{"previews_steam", "789"};
  const auto check = [](const std::vector<preview_item> &items,
                        const std::string &id) {
    const auto ids = assign_preview_ids(items);
    const auto found = ids.find(id);
    return found == ids.end() ? std::nullopt : std::optional(found->second);
  };

  // Works for the ID from workshop.json, which the menus use
  assert(check({{map, "123"}}, "123") == map);
  assert(check({{map, "zm_map"}}, "zm_map") == map);
  assert(check({{other, "123"}}, "123") == other);
  assert(check({{map, "123"}}, "999") == std::nullopt);

  // Claiming another item's ID doesn't take it over, in any order
  assert(check({{mod, "456"}, {other, "456"}, {steam, "456"}}, "456") == steam);
  assert(check({{steam, "456"}, {other, "456"}, {mod, "456"}}, "456") == steam);
  assert(check({{mod, "456"}, {steam, ""}}, "456") == steam);
  assert(check({{mod, "zm_map"}, {map, "zm_map"}}, "zm_map") == map);
  // Nor does a folder in the game's folder that is named like Steam's
  assert(check({{{"previews_mods", "456"}, "456"}, {steam, "456"}}, "456") ==
         steam);
  // Without the real one, the first is shown, which is also what would load
  assert(check({{mod, "123"}, {map, "123"}}, "123") == mod);

  assert(assign_preview_ids({{mod, "../x"}}).size() == 1);
  assert(assign_preview_ids({{mod, ""}}).size() == 1);
  assert(assign_preview_ids({}).empty());
}

void test_preview_sizes() {
  assert(is_preview_file_size_allowed(1));
  assert(is_preview_file_size_allowed(MAX_PREVIEW_FILE_SIZE));
  assert(!is_preview_file_size_allowed(0));
  assert(!is_preview_file_size_allowed(MAX_PREVIEW_FILE_SIZE + 1));
  assert(!is_preview_file_size_allowed(UINT64_MAX));
  static_assert(MAX_PREVIEW_FILE_SIZE >
                uint64_t{MAX_PREVIEW_WIDTH} * MAX_PREVIEW_HEIGHT * 4);

  assert(is_preview_size_allowed(1, 1));
  assert(is_preview_size_allowed(640, 1280));
  assert(!is_preview_size_allowed(641, 1));
  assert(!is_preview_size_allowed(1, 1281));
  assert(!is_preview_size_allowed(0, 10));
  assert(!is_preview_size_allowed(10, 0));
  assert(!is_preview_size_allowed(UINT32_MAX, UINT32_MAX));

  assert(scale_to_cover({640, 360}, {160, 120}) == (image_size{213, 120}));
  assert(scale_to_cover({640, 1280}, {160, 120}) == (image_size{160, 320}));
  assert(scale_to_cover({64, 36}, {160, 120}) == (image_size{64, 36}));
  assert(scale_to_cover({640, 1}, {160, 120}) == (image_size{640, 1}));
  assert(scale_to_cover({1, 1280}, {160, 120}) == (image_size{1, 1280}));

  const crop wide = crop_to_fill({200, 100}, 50, 50);
  assert(wide.left == 0.25F && wide.right == 0.75F);
  assert(wide.top == 0.0F && wide.bottom == 1.0F);
  const crop tall = crop_to_fill({100, 200}, 50, 50);
  assert(tall.top == 0.25F && tall.bottom == 0.75F);
  assert(tall.left == 0.0F && tall.right == 1.0F);
}

std::string png_chunk(const std::string &type, const std::string &content) {
  const auto number = [](const uint32_t value) {
    std::string bytes;
    for (int shift = 24; shift >= 0; shift -= 8) {
      bytes += static_cast<char>(static_cast<uint8_t>(value >> shift));
    }
    return bytes;
  };
  return number(static_cast<uint32_t>(content.size())) + type + content +
         number(png_checksum(type + content));
}

// The pixels are not real ones, because nothing here decodes them
std::string make_png(const std::string &size, const std::string &pixels) {
  return "\x89PNG\r\n\x1A\n" +
         png_chunk("IHDR", size + std::string("\x08\x06\0\0\0", 5)) +
         png_chunk("IDAT", pixels) + png_chunk("IEND", "");
}

void test_saved_previews() {
  assert(fit_preview({640, 360}) == (image_size{640, 360}));
  assert(fit_preview({1920, 1080}) == (image_size{640, 360}));
  assert(fit_preview({64, 64}) == (image_size{64, 64}));
  assert(fit_preview({100, 8192}) == (image_size{15, 1280}));
  assert(fit_preview({1000, 8192}) == (image_size{156, 1280}));
  assert(fit_preview({8192, 1}) == (image_size{640, 1}));
  assert(fit_preview({1, 8192}) == (image_size{1, 1280}));
  assert(fit_preview({UINT32_MAX, UINT32_MAX}) == (image_size{640, 640}));

  // The standard check value of this checksum
  static_assert(png_checksum("123456789") == 0xCBF43926);

  const std::string size("\0\0\x02\x80\0\0\x01\x68", 8); // 640x360
  const std::string good = make_png(size, "pixels");
  assert(is_intact_preview(good));

  // Cut off anywhere, or with any byte changed or added
  for (size_t length = 0; length < good.size(); ++length) {
    assert(!is_intact_preview(good.substr(0, length)));
    std::string changed = good;
    changed[length] = static_cast<char>(changed[length] ^ 0x10);
    assert(!is_intact_preview(changed));
  }
  assert(!is_intact_preview(good + "x"));
  assert(!is_intact_preview("text"));
  assert(!is_intact_preview(std::string(100, '\0')));

  // Whole, but not a picture or not one of an allowed size
  const std::string start = "\x89PNG\r\n\x1A\n";
  const std::string header =
      png_chunk("IHDR", size + std::string("\x08\x06\0\0\0", 5));
  const std::string pixels = png_chunk("IDAT", "pixels");
  const std::string end = png_chunk("IEND", "");
  assert(is_intact_preview(start + header + pixels + end));
  assert(!is_intact_preview(start + header + end));
  assert(!is_intact_preview(start + pixels + end));
  assert(!is_intact_preview(start + pixels + header + end));
  assert(!is_intact_preview(start + header + header + pixels + end));
  assert(!is_intact_preview(start + png_chunk("IHDR", size) + pixels + end));
  for (const std::string &bad :
       {std::string("\0\0\x02\x81\0\0\x01\x68", 8), // 641 wide
        std::string("\0\0\x02\x80\0\0\x05\x01", 8), // 1281 high
        std::string("\0\0\0\0\0\0\x01\x68", 8),
        std::string("\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF", 8)}) {
    assert(!is_intact_preview(make_png(bad, "pixels")));
  }
  assert(!is_intact_preview(
      make_png(size, std::string(MAX_PREVIEW_FILE_SIZE, 'x'))));

  // A part that claims to be longer than the file
  std::string too_long = good;
  too_long.replace(8, 4, "\xFF\xFF\xFF\xFF");
  assert(!is_intact_preview(too_long));
}

void test_recent_cache() {
  recent_cache<std::string> cache(2);
  assert(cache.find(1) == nullptr);
  cache.insert(1, "one");
  cache.insert(2, "two");
  assert(*cache.find(1) == "one"); // Now 2 is the oldest
  cache.insert(3, "three");
  assert(cache.size() == 2);
  assert(cache.find(2) == nullptr);
  assert(*cache.find(1) == "one" && *cache.find(3) == "three");
  cache.insert(3, "new");
  assert(cache.size() == 2 && *cache.find(3) == "new");
  for (size_t i = 0; i < MAX_LISTED_ITEMS; ++i) {
    cache.insert(i, "x");
  }
  assert(cache.size() == 2);
  cache.clear();
  assert(cache.size() == 0 && cache.find(3) == nullptr);
}

void test_filter() {
  std::vector<installed_item> items(4);
  items[1].is_map = true;
  items[3].is_map = true;
  items[3].source = item_source::official;
  using positions = std::vector<size_t>;
  assert(filter_items(items, item_filter::all, false) ==
         (positions{0, 1, 2, 3}));
  assert(filter_items(items, item_filter::maps, false) == (positions{1, 3}));
  assert(filter_items(items, item_filter::mods, false) == (positions{0, 2}));
  assert(filter_items(items, item_filter::all, true) == (positions{0, 1, 2}));
  assert(filter_items(items, item_filter::maps, true) == (positions{1}));
  assert(filter_items(items, item_filter::mods, true) == (positions{0, 2}));
  assert(filter_items({}, item_filter::all, false).empty());
}

void test_layout() {
  assert(is_drag_area(100, 30) && is_drag_area(500, 100));
  assert(!is_drag_area(1037, 32) && !is_drag_area(1059, 32));
  assert(!is_drag_area(900, 95));
  assert(!is_drag_area(100, 200) && !is_drag_area(-1, 10));

  const auto fits = [](const window_size &size, const int32_t width,
                       const int32_t height) {
    return size.width > 0 && size.height > 0 && size.width <= width &&
           size.height <= height;
  };
  const window_size normal = fit_window(1.0F, 1920, 1040);
  assert(normal.scale == 1.0F);
  assert(normal.width == 1100 && normal.height == 760);
  const window_size scaled = fit_window(1.5F, 2560, 1380);
  assert(scaled.width == 1650 && scaled.height == 1140);
  // 150% on a 1080p screen, and a very small screen
  assert(fits(fit_window(1.5F, 1920, 1008), 1920, 1008));
  assert(fits(fit_window(1.0F, 800, 560), 800, 560));
  assert(fit_window(1.0F, 0, -5).scale > 0.0F);
}
} // namespace

int main() {
  test_options();
  test_saved_options();
  test_removed_options();
  test_command_line();
  test_edition();
  test_text();
  test_limit_characters();
  test_appearance();
  test_installed_items();
  test_preview_files();
  test_preview_ids();
  test_preview_sizes();
  test_saved_previews();
  test_recent_cache();
  test_filter();
  test_layout();
  std::printf("All launcher model tests passed (%s)\n",
              std::string{edition::EXE_NAME}.c_str());
}
