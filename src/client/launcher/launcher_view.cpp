#include <std_include.hpp>

#include "launcher_view.hpp"

#include <edition.hpp>

#include <cfloat>
#include <cmath>
#include <initializer_list>
#include <numbers>

// Names, folders and titles come from strangers. They are only ever passed to
// ImDrawList::AddText, which shows any text as it is: a function that takes a
// format would act on "%n", and a widget label or ID on "##".

namespace launcher {
namespace {
// Colors

// The accent shows what is on, chosen or focused. Everything else is grey.
struct palette {
  ImU32 main;
  // Darker, for glow and the lower edge of buttons
  ImU32 deep;
  // Lighter, for the frame around the control that has the keyboard focus
  ImU32 highlight;
};

// The same orange as the tabs of the Workshop menu in the game
// (data/ui_scripts/workshop_menu)
constexpr palette ORANGE{IM_COL32(0xFF, 0x73, 0x00, 0xFF),
                         IM_COL32(0xC4, 0x40, 0x06, 0xFF),
                         IM_COL32(0xFF, 0xC4, 0x86, 0xFF)};
constexpr palette GREEN{IM_COL32(0x3D, 0xDC, 0x7C, 0xFF),
                        IM_COL32(0x14, 0x86, 0x46, 0xFF),
                        IM_COL32(0xB4, 0xFF, 0xD0, 0xFF)};
constexpr palette AMBER{IM_COL32(0xFF, 0xBE, 0x4D, 0xFF),
                        IM_COL32(0xB8, 0x78, 0x14, 0xFF),
                        IM_COL32(0xFF, 0xE8, 0xBC, 0xFF)};

constexpr ImU32 TEXT = IM_COL32(0xF4, 0xF4, 0xF6, 0xFF);
// For options that are off
constexpr ImU32 SOFT_TEXT = IM_COL32(0xC6, 0xC7, 0xCC, 0xFF);
constexpr ImU32 DIM_TEXT = IM_COL32(0x9A, 0x9C, 0xA3, 0xFF);
constexpr ImU32 LINE = IM_COL32(0x3A, 0x3D, 0x44, 0xFF);
constexpr ImU32 PLATE = IM_COL32(0x14, 0x16, 0x1A, 0xFF);
constexpr ImU32 WARNING = IM_COL32(0xFF, 0x5A, 0x4A, 0xFF);
constexpr ImU32 BACKGROUND = IM_COL32(0x08, 0x09, 0x0B, 0xFF);
constexpr ImU32 BACKGROUND_CENTER = IM_COL32(0x20, 0x22, 0x27, 0xFF);

constexpr const palette &find_palette(const theme colors) {
  switch (colors) {
  case theme::green:
    return GREEN;
  case theme::amber:
    return AMBER;
  default:
    return ORANGE;
  }
}

constexpr ImU32 with_alpha(const ImU32 color, const uint32_t alpha) {
  return (color & ~IM_COL32_A_MASK) | (alpha << IM_COL32_A_SHIFT);
}

// Contents

struct option_row {
  option id;
  const char *label;
  // Shown at the bottom of the window. Says what the code does with the option.
  const char *help;
};

constexpr option_row STARTUP_ROWS[] = {
    {option::nointro, "Skip intro videos",
     "Skips the videos that play when the game starts."},
    {option::nocinematics, "Skip all cinematics",
     "Skips every cinematic and video in the game."},
    {option::noforestcinematic, "Skip forest video",
     "Skips the video that plays before you join a Zombies game."},
    {option::ultrawide, "Ultrawide menus",
     "Uses the full width of an ultrawide screen. Some menus may be "
     "misaligned."},
};
constexpr option_row COMPATIBILITY_ROWS[] = {
    {option::nouiscripts, "Game's own menus",
     "Uses the menus of the game, or of a mod, instead of BOIII's."},
    {option::safe, "Safe mode",
     "Starts in a window with vsync off. Try this if the screen stays black."},
    {option::allow_no_steam, "Start without Steam",
     "If Steam isn't installed, warns you and starts anyway. If it is, this "
     "changes nothing."},
};
#ifndef BOIII_GUEST
constexpr option_row ADVANCED_ROWS[] = {
    {option::noconsole, "No console window",
     "Hides the separate console window. Messages are still logged."},
    {option::console, "Developer console",
     "Lets you type commands, in the game (~ key) and in the console window."},
    {option::fulllogs, "Full console log",
     "Removes the size limit of the console log."},
    {option::cheats, "Allow cheats",
     "Allows commands such as god and noclip, also for players in your match."},
};
constexpr const char *CHEATS_NOTE = "Also affects players you host";
constexpr size_t ADVANCED_ROW_COUNT = std::size(ADVANCED_ROWS);
#else
constexpr size_t ADVANCED_ROW_COUNT = 0;
#endif

// Every option but "keep window open", which has its own place below
static_assert(std::size(STARTUP_ROWS) + std::size(COMPATIBILITY_ROWS) +
                  ADVANCED_ROW_COUNT + 1 ==
              LAUNCH_OPTIONS.size());

// Sizes of letters. ImGui wants the height of a whole line instead, which the
// painter works out.
constexpr float TINY_TEXT = 12.5F;
constexpr float SMALL_TEXT = 13.5F;
constexpr float NORMAL_TEXT = 15;
constexpr float LARGE_TEXT = 19;

// Measurements of the Saira fonts, as a part of the letter size
constexpr float LINE_HEIGHT = 1.574F;
// From the top of a line to the middle of its capitals
constexpr float CAPITALS_MIDDLE = 0.791F;

struct control {
  bool pressed = false;
  bool focused = false;
  bool hovered = false;
};

// The line at the bottom. It explains the control under the mouse, or else the
// one with the keyboard focus.
struct help_line {
  std::string_view text;
  bool from_mouse = false;

  void offer(const control &state, const std::string_view help) {
    if (state.hovered || (state.focused && !from_mouse)) {
      text = help;
      from_mouse = state.hovered;
    }
  }
};

// Positions and sizes are in pixels at 100% scaling, relative to the window
class painter {
public:
  painter(const fonts &fonts, const float scale, const appearance &look)
      : fonts_(fonts), scale_(scale), effects_(look.effects),
        colors_(find_palette(look.colors)), list_(ImGui::GetWindowDrawList()) {}

  [[nodiscard]] const palette &colors() const { return colors_; }
  [[nodiscard]] float scale() const { return scale_; }
  [[nodiscard]] bool effects() const { return effects_; }
  [[nodiscard]] ImDrawList *list() const { return list_; }
  [[nodiscard]] ImFont *regular() const { return fonts_.regular; }
  [[nodiscard]] ImFont *bold() const { return fonts_.bold; }
  [[nodiscard]] ImFont *title() const { return fonts_.title; }
  void set_list(ImDrawList *list) { list_ = list; }

  [[nodiscard]] ImVec2 at(const float x, const float y) const {
    return {std::round(x * scale_), std::round(y * scale_)};
  }

  [[nodiscard]] float line() const {
    return std::max(1.0F, std::round(scale_));
  }

  // Shapes

  void fill(const rectangle &area, const ImU32 color) const {
    list_->AddRectFilled(at(area.left, area.top), at(area.right, area.bottom),
                         color);
  }

  // From one color at the left to another at the right
  void fade(const rectangle &area, const ImU32 left, const ImU32 right) const {
    list_->AddRectFilledMultiColor(at(area.left, area.top),
                                   at(area.right, area.bottom), left, right,
                                   right, left);
  }

  // One screen pixel high at 100% scaling, along the top or bottom of an area
  void top_line(const rectangle &area, const ImU32 color) const {
    fill({area.left, area.top, area.right, area.top + 1}, color);
  }
  void bottom_line(const rectangle &area, const ImU32 color) const {
    fill({area.left, area.bottom - 1, area.right, area.bottom}, color);
  }

  void outline(const rectangle &area, const ImU32 color) const {
    list_->AddRect(at(area.left, area.top), at(area.right, area.bottom), color,
                   0, 0, line());
  }

  // Leans to the right by `slant`
  void slanted(const rectangle &area, const float slant,
               const ImU32 color) const {
    list_->AddQuadFilled(
        at(area.left + slant, area.top), at(area.right + slant, area.top),
        at(area.right, area.bottom), at(area.left, area.bottom), color);
  }

  // A plate without its top left and bottom right corners
  void cut_plate(const rectangle &area, const float cut, const ImU32 color,
                 const ImU32 edge) const {
    const std::array points{
        at(area.left + cut, area.top),     at(area.right, area.top),
        at(area.right, area.bottom - cut), at(area.right - cut, area.bottom),
        at(area.left, area.bottom),        at(area.left, area.top + cut)};
    const auto count = static_cast<int32_t>(points.size());
    list_->AddConvexPolyFilled(points.data(), count, color);
    list_->AddPolyline(points.data(), count, edge, ImDrawFlags_Closed, line());
  }

  // A line through all points. Not rounded to whole pixels, or slanted parts
  // would look bent.
  void path(const std::initializer_list<ImVec2> points, const ImU32 color,
            const float width) const {
    list_->PathClear();
    for (const ImVec2 &point : points) {
      list_->PathLineTo({point.x * scale_, point.y * scale_});
    }
    list_->PathStroke(color, 0, width * scale_);
  }

  // Like the strips of molten metal on the game's cover: a bright core with a
  // wide, faint glow. `strength` goes from 0 to 1.
  void molten(const std::initializer_list<ImVec2> points,
              const float strength) const {
    const auto alpha = [strength](const float value) {
      return static_cast<uint32_t>(value * strength);
    };
    if (effects_) {
      for (const float width : {26.0F, 18.0F, 12.0F, 8.0F}) {
        path(points, with_alpha(colors_.deep, alpha(26)), width);
      }
    }
    path(points, with_alpha(colors_.main, alpha(215)), 3.2F);
    path(points, with_alpha(colors_.highlight, alpha(200)), 1.1F);
  }

  // A soft glow around bright areas: a few larger, faint copies
  void glow(const rectangle &area) const {
    if (!effects_) {
      return;
    }
    for (int32_t i = 1; i <= 6; ++i) {
      const auto grow = static_cast<float>(i) * 1.5F;
      list_->AddRectFilled(at(area.left - grow, area.top - grow),
                           at(area.right + grow, area.bottom + grow),
                           with_alpha(colors_.main, 12), grow * scale_);
    }
  }

  // Text

  // What ImGui calls the font size. Whole pixels, or thin parts of letters blur
  // away, such as the underscores in folder names.
  [[nodiscard]] float line_size(const float text_size) const {
    return std::round(text_size * LINE_HEIGHT * scale_);
  }

  // Where a line has to start so that its capitals are centered on `y`
  [[nodiscard]] ImVec2 line_start(const float x, const float y,
                                  const float text_size) const {
    const float above = line_size(text_size) * CAPITALS_MIDDLE / LINE_HEIGHT;
    return {std::round(x * scale_), std::round((y * scale_) - above)};
  }

  [[nodiscard]] float text_width(const std::string_view text, const float size,
                                 ImFont *const font) const {
    return font->CalcTextSizeA(line_size(size), FLT_MAX, 0, text.data(),
                               text.data() + text.size())
               .x /
           scale_;
  }

  // Vertically centered on `y`
  void text(const float x, const float y, const std::string_view text,
            const float size, const ImU32 color, ImFont *const font) const {
    list_->AddText(font, line_size(size), line_start(x, y, size), color,
                   text.data(), text.data() + text.size());
  }

  void centered_text(const rectangle &area, const std::string_view text,
                     const float size, const ImU32 color,
                     ImFont *const font) const {
    this->text((area.left + area.right - text_width(text, size, font)) / 2,
               (area.top + area.bottom) / 2, text, size, color, font);
  }

  // Ends in "..." if the text is wider than `width`
  void fitted_text(const float x, const float y, const std::string_view text,
                   const float size, const ImU32 color, ImFont *const font,
                   const float width) const {
    if (text_width(text, size, font) <= width) {
      this->text(x, y, text, size, color, font);
      return;
    }
    constexpr std::string_view DOTS = "...";
    const char *end = nullptr;
    font->CalcTextSizeA(line_size(size),
                        (width - text_width(DOTS, size, font)) * scale_, 0,
                        text.data(), text.data() + text.size(), &end);
    const std::string_view start(text.data(), end);
    this->text(x, y, trim_spaces(start).append(DOTS), size, color, font);
  }

  // Only for the launcher's own texts, which are plain ASCII
  void spaced_text(float x, const float y, const std::string_view text,
                   const float size, const ImU32 color,
                   const float spacing) const {
    for (size_t i = 0; i < text.size(); ++i) {
      const std::string_view character = text.substr(i, 1);
      this->text(x, y, character, size, color, fonts_.bold);
      x += text_width(character, size, fonts_.bold) + spacing;
    }
  }

private:
  const fonts &fonts_;
  float scale_;
  bool effects_;
  const palette &colors_;
  ImDrawList *list_;
};

control add_control(const painter &paint, const char *id,
                    const rectangle &area) {
  const ImVec2 start = paint.at(area.left, area.top);
  const ImVec2 end = paint.at(area.right, area.bottom);
  ImGui::SetCursorScreenPos(start);
  control result;
  // Without EnableNav, the keyboard would skip it
  result.pressed = ImGui::InvisibleButton(
      id, {end.x - start.x, end.y - start.y}, ImGuiButtonFlags_EnableNav);
  result.focused = ImGui::IsItemFocused() && ImGui::GetIO().NavVisible;
  result.hovered = ImGui::IsItemHovered();
  return result;
}

// Around the control that has the keyboard focus, whatever its state
void draw_focus(const painter &paint, const rectangle &area,
                const control &state) {
  if (state.focused) {
    paint.outline(
        {area.left - 2, area.top - 2, area.right + 2, area.bottom + 2},
        paint.colors().highlight);
  }
}

// Capital letters, for the launcher's own texts and the player's initial. Other
// characters than a to z stay as they are.
std::string to_upper_ascii(const std::string_view text) {
  std::string result{text};
  std::ranges::transform(result, result.begin(), [](const char character) {
    return character >= 'a' && character <= 'z'
               ? static_cast<char>(character - ('a' - 'A'))
               : character;
  });
  return result;
}

void draw_heading(const painter &paint, const float x, const float y,
                  const std::string_view title) {
  paint.slanted({x, y - 6, x + 4, y + 6}, 3, paint.colors().main);
  paint.text(x + 13, y, title, NORMAL_TEXT, TEXT, paint.bold());
}

// A button with a switch. The word, the position and the brightness all show
// the state, so it doesn't depend on seeing the color.
bool draw_toggle(const painter &paint, const char *id, const rectangle &area,
                 const std::string_view label, const bool on,
                 const std::string_view help_text, help_line &help,
                 const bool warn = false, const std::string_view note = {}) {
  const palette &colors = paint.colors();
  const control state = add_control(paint, id, area);
  help.offer(state, help_text);

  const bool lit = state.focused || state.hovered;
  const ImU32 bright = warn ? WARNING : colors.main;
  paint.fill(area, with_alpha(PLATE, 232));
  if (on) {
    paint.fade(area, with_alpha(bright, 58), with_alpha(bright, 8));
  }
  paint.top_line(area, with_alpha(LINE, 210));
  paint.fill({area.left, area.top, area.left + 3, area.bottom},
             on || warn ? bright : LINE);
  if (lit) {
    paint.fade(area, with_alpha(colors.main, 120), with_alpha(colors.main, 26));
    paint.top_line(area, colors.main);
    paint.bottom_line(area, colors.main);
  }

  constexpr float PADDING = 15;
  const float middle = (area.top + area.bottom) / 2;
  const float label_y = note.empty() ? middle : middle - 8;
  paint.text(area.left + PADDING, label_y, to_upper_ascii(label), NORMAL_TEXT,
             on || lit ? TEXT : SOFT_TEXT, paint.regular());
  if (!note.empty()) {
    paint.text(area.left + PADDING, middle + 10, note, SMALL_TEXT, bright,
               paint.regular());
  }

  constexpr float SLANT = 4;
  constexpr float HALF = 15;
  const float left = area.right - 46;
  const float right = left + HALF + 3;
  paint.slanted({left, label_y - 5, left + HALF, label_y + 5}, SLANT,
                on ? LINE : DIM_TEXT);
  paint.slanted({right, label_y - 5, right + HALF, label_y + 5}, SLANT,
                on ? bright : LINE);
  const std::string_view word = on ? "ON" : "OFF";
  ImFont *const font = on ? paint.bold() : paint.regular();
  paint.text(left - 9 - paint.text_width(word, NORMAL_TEXT, font), label_y,
             word, NORMAL_TEXT, on ? bright : DIM_TEXT, font);
  draw_focus(paint, area, state);
  return state.pressed;
}

constexpr float CHOICE_PADDING = 26;

float choice_width(const painter &paint, const std::string_view label) {
  // Bold, although only the chosen one is, so that choosing moves nothing
  return std::ceil(paint.text_width(label, NORMAL_TEXT, paint.bold())) +
         CHOICE_PADDING;
}

bool draw_choice(const painter &paint, const char *id, const rectangle &area,
                 const std::string_view label, const bool chosen) {
  const palette &colors = paint.colors();
  const control state = add_control(paint, id, area);
  if (chosen) {
    paint.fill(area, colors.main);
    paint.top_line(area, colors.highlight);
    paint.fill({area.left, area.bottom - 2, area.right, area.bottom},
               colors.deep);
  } else {
    paint.fill(area, with_alpha(state.hovered ? LINE : PLATE, 235));
    paint.bottom_line(area, LINE);
  }
  paint.centered_text(area, label, NORMAL_TEXT, chosen ? BACKGROUND : SOFT_TEXT,
                      chosen ? paint.bold() : paint.regular());
  draw_focus(paint, area, state);
  return state.pressed;
}

// Header

int edit_name(ImGuiInputTextCallbackData *data) {
  if (data->EventFlag == ImGuiInputTextFlags_CallbackEdit) {
    const std::string_view text(data->Buf,
                                static_cast<size_t>(data->BufTextLen));
    const auto kept = static_cast<int32_t>(
        limit_characters(text, MAX_PLAYER_NAME_LENGTH).size());
    if (kept < data->BufTextLen) {
      data->DeleteChars(kept, data->BufTextLen - kept);
    }
  }
  static_cast<view_state *>(data->UserData)->name_cursor = data->CursorPos;
  return 0;
}

// A hexagon with the first letter of the name, like an emblem
void draw_emblem(const painter &paint, const ImVec2 center,
                 const std::string_view name) {
  const palette &colors = paint.colors();
  const float scale = paint.scale();
  const ImVec2 middle = paint.at(center.x, center.y);
  paint.list()->AddNgonFilled(middle, 23 * scale, BACKGROUND, 6);
  paint.list()->AddNgon(middle, 23 * scale, colors.main, 6, 1.6F * scale);
  paint.list()->AddNgon(middle, 18.5F * scale, with_alpha(colors.main, 90), 6,
                        paint.line());
  paint.centered_text({center.x, center.y, center.x, center.y},
                      to_upper_ascii(limit_characters(name, 1)), 22, TEXT,
                      paint.bold());
}

void draw_name_box(const painter &paint, view_state &state) {
  const palette &colors = paint.colors();
  paint.fill(NAME_BOX, with_alpha(PLATE, 225));
  paint.fade(NAME_BOX, with_alpha(colors.main, 46), 0);
  paint.fill({NAME_BOX.left, NAME_BOX.top, NAME_BOX.right, NAME_BOX.top + 2},
             colors.main);
  paint.bottom_line(NAME_BOX, LINE);

  constexpr float LEFT = NAME_BOX.left + 68;
  constexpr float RIGHT = NAME_BOX.right - 12;
  constexpr float MIDDLE = NAME_BOX.top + 40;
  paint.text(LEFT, NAME_BOX.top + 17, "PLAYER NAME", SMALL_TEXT, colors.main,
             paint.bold());

  // ImGui edits the text, but its cursor is hidden: it is as high as a line,
  // which is a lot more than a letter in this font
  ImGui::PushFont(paint.bold(), paint.line_size(LARGE_TEXT));
  ImGui::PushStyleColor(ImGuiCol_Text, TEXT);
  ImGui::PushStyleColor(ImGuiCol_InputTextCursor, 0);
  ImGui::PushStyleColor(ImGuiCol_FrameBg, 0);
  ImGui::PushStyleColor(ImGuiCol_NavCursor, 0);
  ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, with_alpha(colors.main, 110));
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {0, 0});
  ImGui::SetCursorScreenPos(paint.line_start(LEFT, MIDDLE, LARGE_TEXT));
  ImGui::SetNextItemWidth((RIGHT - LEFT) * paint.scale());
  if (state.focus_name) {
    ImGui::SetKeyboardFocusHere();
    state.focus_name = false;
  }
  ImGui::InputText("##name", state.player_name.data(), state.player_name.size(),
                   ImGuiInputTextFlags_CallbackEdit |
                       ImGuiInputTextFlags_CallbackAlways |
                       ImGuiInputTextFlags_NoHorizontalScroll,
                   edit_name, &state);
  const bool active = ImGui::IsItemActive();
  const bool hovered = ImGui::IsItemHovered();
  const bool focused =
      active || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
  ImGui::PopStyleVar();
  ImGui::PopStyleColor(5);
  ImGui::PopFont();

  const std::string_view name(state.player_name.data());
  draw_emblem(paint,
              {NAME_BOX.left + 33, (NAME_BOX.top + NAME_BOX.bottom + 2) / 2},
              name);
  // The line under the name shows that it can be changed
  paint.fill({LEFT, NAME_BOX.bottom - 9, RIGHT, NAME_BOX.bottom - 8},
             focused || hovered ? colors.main : DIM_TEXT);
  if (active) {
    const size_t cursor = std::min(
        static_cast<size_t>(std::max(state.name_cursor, 0)), name.size());
    // A name of only wide letters is wider than the box, which cuts it off
    const float x = std::min(LEFT + paint.text_width(name.substr(0, cursor),
                                                     LARGE_TEXT, paint.bold()),
                             RIGHT);
    paint.fill({x, MIDDLE - 9, x + 2, MIDDLE + 9}, colors.highlight);
  }
  if (focused) {
    paint.outline({NAME_BOX.left - 3, NAME_BOX.top - 3, NAME_BOX.right + 3,
                   NAME_BOX.bottom + 3},
                  colors.highlight);
  }
}

void draw_title_buttons(const painter &paint, view_result &result) {
  const palette &colors = paint.colors();
  const control minimize = add_control(paint, "minimize", MINIMIZE_BUTTON);
  paint.path({{1033, 36}, {1042, 36}},
             minimize.hovered ? colors.main : DIM_TEXT, 1.3F);
  draw_focus(paint, MINIMIZE_BUTTON, minimize);
  result.minimize = minimize.pressed;

  const control close = add_control(paint, "close", CLOSE_BUTTON);
  for (const float direction : {-1.0F, 1.0F}) {
    paint.path(
        {{1058.5F - (4 * direction), 28}, {1058.5F + (4 * direction), 36}},
        close.hovered ? colors.main : DIM_TEXT, 1.3F);
  }
  draw_focus(paint, CLOSE_BUTTON, close);
  result.exit |= close.pressed;
}

// Three bars close together, a little narrower between top and bottom
void draw_numeral(const painter &paint, const float x, const float top,
                  const float bottom) {
  constexpr float BAR = 12;
  constexpr float STEP = 16;
  constexpr float NOTCH = 3;
  constexpr float SERIF = 11;
  constexpr float RIGHT = (2 * STEP) + BAR;
  const ImU32 color = paint.colors().main;
  paint.glow({x, top, x + RIGHT, bottom});
  // Keeps the glow out of the gaps
  paint.fill({x + NOTCH, top, x + RIGHT - NOTCH, bottom}, BACKGROUND);
  for (int32_t i = 0; i < 3; ++i) {
    const float left = x + (static_cast<float>(i) * STEP);
    const float right = left + BAR;
    paint.fill({left, top, right, top + SERIF}, color);
    paint.fill({left + (i == 0 ? NOTCH : 0), top + SERIF,
                right - (i == 2 ? NOTCH : 0), bottom - SERIF},
               color);
    paint.fill({left, bottom - SERIF, right, bottom}, color);
  }
}

void draw_header(const painter &paint, const std::string_view version) {
  const std::string product = to_upper_ascii(edition::NAME);
  paint.text(34, 32, product, SMALL_TEXT, SOFT_TEXT, paint.bold());
  paint.text(42 + paint.text_width(product, SMALL_TEXT, paint.bold()), 32,
             version, SMALL_TEXT, DIM_TEXT, paint.regular());

  paint.spaced_text(35, 58, "CALL OF DUTY", 17.5F, SOFT_TEXT, 3.4F);
  constexpr std::string_view TITLE = "BLACK OPS";
  constexpr float TITLE_SIZE = 64;
  constexpr float TITLE_MIDDLE = 99;
  paint.text(31, TITLE_MIDDLE, TITLE, TITLE_SIZE, TEXT, paint.title());
  draw_numeral(paint, 43 + paint.text_width(TITLE, TITLE_SIZE, paint.title()),
               TITLE_MIDDLE - 22, TITLE_MIDDLE + 22);

  paint.fade({34, 138, 1066, 139}, paint.colors().main, LINE);
  for (const float x : {34.0F, 352.0F, 1063.0F}) {
    paint.fill({x, 137, x + 3, 140}, TEXT);
  }
}

// Launch options

constexpr rectangle LEFT_COLUMN{34, 152, 334, 654};

// Returns where the next group starts
template <size_t Count>
float draw_options(const painter &paint, view_state &state,
                   const std::string_view title,
                   const option_row (&rows)[Count], float y, help_line &help) {
  constexpr float HEADING = 29;
  constexpr float ROW = 30;
  constexpr float ROW_WITH_NOTE = 46;
  constexpr float GAP = 4;
  constexpr float GROUP_GAP = 9;
  draw_heading(paint, LEFT_COLUMN.left, y + 12, title);
  const float line = LEFT_COLUMN.left + 23 +
                     paint.text_width(title, NORMAL_TEXT, paint.bold());
  paint.fill({line, y + 12, LEFT_COLUMN.right, y + 13}, with_alpha(LINE, 160));
  y += HEADING;
  for (const option_row &row : rows) {
    const bool on = has_option(state.options, row.id);
#ifdef BOIII_GUEST
    constexpr bool warn = false;
    constexpr const char *CHEATS_NOTE = "";
#else
    const bool warn = row.id == option::cheats;
#endif
    const float height = warn ? ROW_WITH_NOTE : ROW;
    ImGui::PushID(static_cast<int32_t>(row.id));
    if (draw_toggle(paint, "option",
                    {LEFT_COLUMN.left, y, LEFT_COLUMN.right, y + height},
                    row.label, on, row.help, help, warn,
                    warn ? CHEATS_NOTE : "")) {
      set_option(state.options, row.id, !on);
    }
    ImGui::PopID();
    y += height + GAP;
  }
  return y + GROUP_GAP;
}

void draw_option_groups(const painter &paint, view_state &state,
                        help_line &help) {
  float y = LEFT_COLUMN.top;
  y = draw_options(paint, state, "STARTUP", STARTUP_ROWS, y, help);
  y = draw_options(paint, state, "COMPATIBILITY", COMPATIBILITY_ROWS, y, help);
#ifndef BOIII_GUEST
  draw_options(paint, state, "ADVANCED", ADVANCED_ROWS, y, help);
#endif
}

// Installed maps and mods

// Three whole rows of cards fit
constexpr rectangle GRID{352, 185, 1066, 652};
constexpr float CARD_HEIGHT = 149;
constexpr float CARD_GAP = 10;
constexpr size_t CARD_COLUMNS = 3;
constexpr float SCROLLBAR_WIDTH = 5;

void draw_preview(const painter &paint, const rectangle &area,
                  const preview &image) {
  if (image.state == preview_state::ready && image.size.width > 0 &&
      image.size.height > 0) {
    const crop part = crop_to_fill(image.size, area.right - area.left,
                                   area.bottom - area.top);
    paint.list()->AddImage(image.texture, paint.at(area.left, area.top),
                           paint.at(area.right, area.bottom),
                           {part.left, part.top}, {part.right, part.bottom});
    return;
  }

  paint.fill(area, IM_COL32(0x10, 0x11, 0x14, 0xFF));
  const float height = area.bottom - area.top;
  paint.list()->PushClipRect(paint.at(area.left, area.top),
                             paint.at(area.right, area.bottom), true);
  for (float x = area.left - height; x < area.right; x += 11) {
    paint.path({{x, area.bottom}, {x + height, area.top}},
               IM_COL32(0xFF, 0xFF, 0xFF, 9), 3);
  }
  paint.list()->PopClipRect();
  if (image.state == preview_state::missing) {
    paint.centered_text(area, "NO PREVIEW YET", SMALL_TEXT, DIM_TEXT,
                        paint.regular());
  }
}

std::string_view source_name(const item_source source) {
  switch (source) {
  case item_source::official:
    return "Base game or DLC";
  case item_source::steam:
    return "Steam";
  default:
    return "Game folder";
  }
}

std::string_view empty_list_text(const view_state &state) {
  if (state.filter == item_filter::mods) {
    return "No mods in the game folder or from Steam.";
  }
  if (state.added_only) {
    return state.filter == item_filter::maps
               ? "No added maps in the game folder or from Steam."
               : "No added maps or mods in the game folder or from Steam.";
  }
  return "Nothing in the game folder or from Steam.";
}

void draw_card(const painter &paint, const rectangle &area,
               const installed_item &item, const preview &image,
               const control &state) {
  const palette &colors = paint.colors();
  const bool lit = state.focused || state.hovered;
  const float divider = area.top + PREVIEW_AREA.y;
  draw_preview(paint, {area.left, area.top, area.right, divider}, image);

  const rectangle tag{area.left, area.top, area.left + 38, area.top + 18};
  paint.fill(tag, item.is_map ? BACKGROUND : colors.main);
  paint.centered_text(tag, item.is_map ? "MAP" : "MOD", SMALL_TEXT,
                      item.is_map ? TEXT : BACKGROUND, paint.bold());

  const rectangle strip{area.left, divider, area.right, area.bottom};
  paint.fill(strip, with_alpha(PLATE, 245));
  if (lit) {
    paint.fade(strip, with_alpha(colors.main, 130),
               with_alpha(colors.main, 30));
  }
  paint.top_line(strip, lit ? colors.main : LINE);

  constexpr float PADDING = 10;
  const float left = area.left + PADDING;
  const float width = area.right - area.left - (2 * PADDING);
  paint.fitted_text(left, divider + 15, item.name, NORMAL_TEXT, TEXT,
                    paint.bold(), width);
  const std::string origin =
      std::string{source_name(item.source)} + "  /  " + item.folder;
  paint.fitted_text(left, divider + 33, origin, TINY_TEXT,
                    lit ? SOFT_TEXT : DIM_TEXT, paint.regular(), width);

  // Inside the card, because the list cuts off what is around it
  paint.outline(area, lit ? colors.main : with_alpha(LINE, 220));
  if (state.focused) {
    paint.outline(area, colors.highlight);
    paint.outline(
        {area.left + 2, area.top + 2, area.right - 2, area.bottom - 2},
        colors.highlight);
  }
}

void draw_cards(painter paint, view_state &state,
                const std::function<preview(size_t)> &get_preview,
                help_line &help) {
  paint.set_list(ImGui::GetWindowDrawList());
  const float scale = paint.scale();
  const float origin = ImGui::GetCursorScreenPos().y / scale;
  const float row_height = CARD_HEIGHT + CARD_GAP;
  const size_t count = state.shown_items.size();
  const size_t rows = (count + CARD_COLUMNS - 1) / CARD_COLUMNS;
  const bool scrolls = (static_cast<float>(rows) * row_height) - CARD_GAP >
                       GRID.bottom - GRID.top;
  const float card_width =
      (GRID.right - GRID.left - (CARD_GAP * (CARD_COLUMNS - 1)) -
       (scrolls ? SCROLLBAR_WIDTH + 7 : 0)) /
      CARD_COLUMNS;

  // Tab stops at one card, so nobody has to press it 2000 times to get past
  // the list. The arrow keys move between cards.
  const float scroll = ImGui::GetScrollY() / scale;
  const auto first_row =
      static_cast<size_t>(std::ceil(scroll / row_height - 0.01F));
  const size_t focused_row = state.focused_card / CARD_COLUMNS;
  const bool focus_visible = state.focused_card < count &&
                             focused_row >= first_row &&
                             static_cast<float>(focused_row) * row_height <
                                 scroll + GRID.bottom - GRID.top - CARD_HEIGHT;
  const size_t tab_stop =
      focus_visible ? state.focused_card : first_row * CARD_COLUMNS;

  // The gap after the last row doesn't count, or a full page would scroll
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, CARD_GAP * scale});
  ImGuiListClipper clipper;
  clipper.Begin(static_cast<int32_t>(rows), row_height * scale);
  while (clipper.Step()) {
    for (int32_t row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
      const float top = origin + (static_cast<float>(row) * row_height);
      for (size_t column = 0; column < CARD_COLUMNS; ++column) {
        const size_t position =
            (static_cast<size_t>(row) * CARD_COLUMNS) + column;
        if (position >= count) {
          break;
        }
        const float left =
            GRID.left + (static_cast<float>(column) * (card_width + CARD_GAP));
        const rectangle area{left, top, left + card_width, top + CARD_HEIGHT};
        // The ID is a position in the list, never the item's name
        ImGui::PushID(static_cast<int32_t>(position));
        ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop, position != tab_stop);
        const control card = add_control(paint, "card", area);
        ImGui::PopItemFlag();
        ImGui::PopID();
        if (ImGui::IsItemFocused()) {
          state.focused_card = position;
        }
        if (ImGui::IsItemVisible()) {
          const size_t item = state.shown_items[position];
          // The card may have cut the name off, so show all of it here
          help.offer(card, state.items[item].name);
          draw_card(paint, area, state.items[item], get_preview(item), card);
        }
      }
    }
  }
  ImGui::PopStyleVar();
}

void draw_library(const painter &paint, view_state &state,
                  const std::function<preview(size_t)> &get_preview,
                  help_line &help) {
  constexpr float TOP = LEFT_COLUMN.top;
  constexpr float BUTTON_HEIGHT = 24;
  constexpr float BUTTON_GAP = 3;
  draw_heading(paint, GRID.left, TOP + 12, "INSTALLED MAPS AND MODS");

  struct filter_button {
    item_filter filter;
    const char *id;
    std::string label;
    float width;
  };
  const auto make_button = [&](const item_filter filter, const char *name) {
    const size_t count =
        filter_items(state.items, filter, state.added_only).size();
    std::string label = name + (" " + std::to_string(count));
    const float width = choice_width(paint, label);
    return filter_button{filter, name, std::move(label), width};
  };
  const std::array buttons{make_button(item_filter::all, "ALL"),
                           make_button(item_filter::maps, "MAPS"),
                           make_button(item_filter::mods, "MODS")};
  float x = GRID.right + BUTTON_GAP;
  for (const filter_button &button : buttons) {
    x -= button.width + BUTTON_GAP;
  }
  bool filter_changed = false;
  // Works together with the other three, which count what it leaves
  constexpr std::string_view ADDED_LABEL = "ADDED ONLY";
  // Fixed, so it stays under the mouse when the counts change. Leaves room for
  // counts of four digits.
  constexpr float ADDED_RIGHT = 760;
  if (draw_choice(paint, "added",
                  {ADDED_RIGHT - choice_width(paint, ADDED_LABEL), TOP,
                   ADDED_RIGHT, TOP + BUTTON_HEIGHT},
                  ADDED_LABEL, state.added_only)) {
    state.added_only = !state.added_only;
    filter_changed = true;
  }
  for (const filter_button &button : buttons) {
    if (draw_choice(paint, button.id,
                    {x, TOP, x + button.width, TOP + BUTTON_HEIGHT},
                    button.label, state.filter == button.filter) &&
        state.filter != button.filter) {
      state.filter = button.filter;
      filter_changed = true;
    }
    x += button.width + BUTTON_GAP;
  }
  if (filter_changed || state.first_frame) {
    state.shown_items =
        filter_items(state.items, state.filter, state.added_only);
    state.focused_card = 0;
  }

  const ImVec2 start = paint.at(GRID.left, GRID.top);
  const ImVec2 end = paint.at(GRID.right, GRID.bottom);
  ImGui::SetCursorScreenPos(start);
  // NavFlattened lets the arrow keys move in and out of the list
  if (ImGui::BeginChild("cards", {end.x - start.x, end.y - start.y},
                        ImGuiChildFlags_NavFlattened,
                        ImGuiWindowFlags_NoBackground)) {
    if (filter_changed) {
      ImGui::SetScrollY(0);
    }
    if (!state.shown_items.empty()) {
      draw_cards(paint, state, get_preview, help);
    }
  }
  ImGui::EndChild();
  if (state.shown_items.empty()) {
    paint.text(GRID.left, GRID.top + 14, empty_list_text(state), NORMAL_TEXT,
               DIM_TEXT, paint.regular());
  }
}

// Footer

// Which key does what, each key in a small box
void draw_key_hints(const painter &paint, float x, const float y) {
  constexpr std::pair<std::string_view, std::string_view> HINTS[] = {
      {"ENTER", "Launch"}, {"ESC", "Exit"},     {"TAB", "Next"},
      {"ARROWS", "Move"},  {"SPACE", "Change"},
  };
  for (const auto &[key, action] : HINTS) {
    const rectangle box{x, y - 9,
                        x + 12 + paint.text_width(key, TINY_TEXT, paint.bold()),
                        y + 9};
    paint.fill(box, with_alpha(LINE, 200));
    paint.bottom_line(box, DIM_TEXT);
    paint.centered_text(box, key, TINY_TEXT, TEXT, paint.bold());
    paint.text(box.right + 7, y, action, SMALL_TEXT, DIM_TEXT, paint.regular());
    x = box.right + 27 + paint.text_width(action, SMALL_TEXT, paint.regular());
  }
}

void draw_launch_button(const painter &paint, const rectangle &area,
                        const control &state) {
  const palette &colors = paint.colors();
  const float middle = (area.top + area.bottom) / 2;
  paint.glow(area);
  paint.cut_plate(area, 10, state.hovered ? colors.highlight : colors.main,
                  colors.highlight);
  for (int32_t i = 0; i < 3; ++i) {
    for (const float start : {area.left + 13, area.right - 40}) {
      const float x = start + (static_cast<float>(i) * 9);
      paint.slanted({x, middle - 8, x + 4, middle + 8}, 5,
                    with_alpha(BACKGROUND, 90));
    }
  }

  constexpr std::string_view LABEL = "LAUNCH";
  constexpr float SIZE = 27;
  constexpr float SPACING = 3;
  // No space after the last letter, or the word would sit left of the middle
  const float width = paint.text_width(LABEL, SIZE, paint.bold()) +
                      (SPACING * static_cast<float>(LABEL.size() - 1));
  paint.spaced_text((area.left + area.right - width) / 2, middle, LABEL, SIZE,
                    BACKGROUND, SPACING);
  if (state.focused) {
    paint.cut_plate(
        {area.left - 4, area.top - 4, area.right + 4, area.bottom + 4}, 12, 0,
        TEXT);
  }
}

void draw_footer(const painter &paint, view_state &state, view_result &result,
                 help_line &help) {
  const palette &colors = paint.colors();
  constexpr float MIDDLE = 690;
  constexpr float TOP = MIDDLE - 15;
  constexpr float BOTTOM = MIDDLE + 15;
  paint.fill({34, 662, 1066, 663}, LINE);

  const bool keep_open = has_option(state.options, option::keep_launcher);
  if (draw_toggle(
          paint, "keep", {LEFT_COLUMN.left, TOP, LEFT_COLUMN.right, BOTTOM},
          "Keep launcher open", keep_open,
          "Leaves this window open after the game has started.", help)) {
    set_option(state.options, option::keep_launcher, !keep_open);
  }
  if (draw_toggle(paint, "effects", {352, TOP, 548, BOTTOM}, "Screen effects",
                  state.look.effects, "Glow, and the strips at the sides.",
                  help)) {
    state.look.effects = !state.look.effects;
    result.look_changed = true;
  }

  const auto choose = [&](const theme value, const char *label,
                          const rectangle &area) {
    if (draw_choice(paint, label, area, label, state.look.colors == value) &&
        state.look.colors != value) {
      state.look.colors = value;
      result.look_changed = true;
    }
  };
  choose(theme::orange, "ORANGE", {558, TOP, 624, BOTTOM});
  choose(theme::green, "GREEN", {627, TOP, 685, BOTTOM});
  choose(theme::amber, "AMBER", {688, TOP, 746, BOTTOM});

  constexpr rectangle EXIT_AREA{756, MIDDLE - 21, 830, MIDDLE + 21};
  const control exit = add_control(paint, "exit", EXIT_AREA);
  paint.cut_plate(EXIT_AREA, 8, with_alpha(exit.hovered ? LINE : PLATE, 240),
                  exit.hovered ? colors.main : DIM_TEXT);
  paint.centered_text(EXIT_AREA, "EXIT", 17.5F, TEXT, paint.bold());
  draw_focus(paint, EXIT_AREA, exit);
  result.exit |= exit.pressed;

  constexpr rectangle LAUNCH_AREA{840, MIDDLE - 21, 1066, MIDDLE + 21};
  const control launch = add_control(paint, "launch", LAUNCH_AREA);
  if (state.first_frame) {
    ImGui::SetItemDefaultFocus();
  }
  draw_launch_button(paint, LAUNCH_AREA, launch);
  result.launch |= launch.pressed;

  constexpr float HELP = 733;
  if (help.text.empty()) {
    draw_key_hints(paint, 34, HELP);
  } else {
    paint.slanted({34, HELP - 6, 38, HELP + 6}, 3, colors.main);
    paint.fitted_text(47, HELP, help.text, NORMAL_TEXT, TEXT, paint.regular(),
                      1000);
  }
}

// Background. Nothing here changes over time, so it can't flicker.

void draw_honeycomb(const painter &paint) {
  constexpr float RADIUS = 13;
  constexpr float COLUMN = RADIUS * 1.7320508F;
  constexpr float ROW = RADIUS * 1.5F;
  // Fades out to both sides
  constexpr float MIDDLE = 730;
  constexpr float REACH = 260;
  const float scale = paint.scale();
  for (int32_t row = 0; row < 7; ++row) {
    for (int32_t column = 0; column < 24; ++column) {
      const float x = MIDDLE - REACH + (row % 2 == 0 ? 0 : COLUMN / 2) +
                      (static_cast<float>(column) * COLUMN);
      const float strength = 1 - (std::abs(x - MIDDLE) / REACH);
      if (strength <= 0) {
        continue;
      }
      const float y = 4 + (static_cast<float>(row) * ROW);
      for (int32_t corner = 0; corner < 6; ++corner) {
        const float angle = (static_cast<float>(corner) + 0.5F) *
                            (std::numbers::pi_v<float> / 3);
        paint.list()->PathLineTo({(x + (RADIUS * std::cos(angle))) * scale,
                                  (y + (RADIUS * std::sin(angle))) * scale});
      }
      paint.list()->PathStroke(
          IM_COL32(0xFF, 0xFF, 0xFF, static_cast<int32_t>(strength * 20)),
          ImDrawFlags_Closed, paint.line());
    }
  }
}

void draw_background(const painter &paint) {
  constexpr float WIDTH = WINDOW_WIDTH;
  constexpr float HEIGHT = WINDOW_HEIGHT;
  constexpr float MIDDLE_X = WIDTH / 2;
  constexpr float MIDDLE_Y = HEIGHT / 2;
  paint.fill({0, 0, WIDTH, HEIGHT}, BACKGROUND);
  const auto quarter = [&](const ImVec2 start, const ImVec2 end,
                           const std::array<ImU32, 4> &corners) {
    paint.list()->AddRectFilledMultiColor(start, end, corners[0], corners[1],
                                          corners[2], corners[3]);
  };
  // Lighter in the middle and up to the top edge, darker everywhere else
  constexpr ImU32 LIGHT = BACKGROUND_CENTER;
  constexpr ImU32 DARK = BACKGROUND;
  quarter(paint.at(0, 0), paint.at(MIDDLE_X, MIDDLE_Y),
          {DARK, LIGHT, LIGHT, DARK});
  quarter(paint.at(MIDDLE_X, 0), paint.at(WIDTH, MIDDLE_Y),
          {LIGHT, DARK, DARK, LIGHT});
  quarter(paint.at(0, MIDDLE_Y), paint.at(MIDDLE_X, HEIGHT),
          {DARK, LIGHT, DARK, DARK});
  quarter(paint.at(MIDDLE_X, MIDDLE_Y), paint.at(WIDTH, HEIGHT),
          {LIGHT, DARK, DARK, DARK});

  draw_honeycomb(paint);
  paint.molten({{668, 0}, {668, 34}, {690, 66}, {690, 138}}, 0.85F);
  paint.molten({{684, 0}, {684, 30}, {706, 62}, {706, 138}}, 0.5F);
  if (paint.effects()) {
    // In the margins, where there is nothing to read
    paint.molten(
        {{13, 0}, {13, 210}, {19, 235}, {19, 520}, {9, 560}, {9, HEIGHT}},
        0.8F);
    paint.molten({{WIDTH - 13, 0},
                  {WIDTH - 13, 210},
                  {WIDTH - 19, 235},
                  {WIDTH - 19, 520},
                  {WIDTH - 9, 560},
                  {WIDTH - 9, HEIGHT}},
                 0.8F);
  }
  paint.outline({0, 0, WIDTH, HEIGHT}, LINE);
}
} // namespace

void configure_imgui() {
  ImGuiIO &io = ImGui::GetIO();
  // Never read or write files next to the game
  io.IniFilename = nullptr;
  io.LogFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.ConfigInputTextCursorBlink = false;
}

view_result draw_view(view_state &state, const fonts &fonts, const float scale,
                      const std::function<preview(size_t item)> &get_preview) {
  view_result result;
  // The colors for this frame, even if a button changes them during it
  const appearance look = state.look;

  ImGui::SetNextWindowPos({0, 0});
  ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
  ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, SCROLLBAR_WIDTH * scale);
  ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarRounding, 0);
  // Each control draws its own frame when it has the focus
  ImGui::PushStyleColor(ImGuiCol_NavCursor, 0);
  ImGui::Begin("launcher", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_NoBringToFrontOnFocus);
  {
    const painter paint(fonts, scale, look);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, 0);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, LINE);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, DIM_TEXT);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, paint.colors().main);

    // The order here is the order of the Tab key
    draw_background(paint);
    draw_header(paint, state.version);
    draw_name_box(paint, state);
    help_line help;
    draw_option_groups(paint, state, help);
    draw_library(paint, state, get_preview, help);
    draw_footer(paint, state, result, help);
    draw_title_buttons(paint, result);
    result.launch |= ImGui::IsKeyPressed(LAUNCH_KEY, false);
    ImGui::PopStyleColor(4);
  }
  ImGui::End();
  ImGui::PopStyleColor();
  ImGui::PopStyleVar(5);

  if (state.first_frame) {
    ImGui::SetNavCursorVisible(true);
    state.first_frame = false;
  }
  return result;
}
} // namespace launcher
