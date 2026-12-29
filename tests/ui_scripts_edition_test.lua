-- Run from the repository root:
-- lua5.1 tests/ui_scripts_edition_test.lua
--
-- Loads the settings menus the way boiii.exe and boiii-client.exe do, with
-- stand-ins for the game's functions, and compares the options they offer. The
-- menus themselves can only be seen in the game.

-- Any field gives another stand-in, and any call does nothing
local function anything()
  return setmetatable({}, {
    __index = function(self, key)
      local value = anything()
      rawset(self, key, value)
      return value
    end,
    __call = function()
      return anything()
    end,
  })
end

local function load_menu(path, map, engine)
  local dvars = { boiii_allowCheats = 1 }
  local sources = {}
  local env = setmetatable({
    CoD = anything(),
    DataSources = {},
    Dvar = {},
    Enum = { eModes = { MODE_MULTIPLAYER = 1 }, LUIAlignment = {}, LUIButton = {} },
    LUI = { createMenu = {} },
    require = function() end,
  }, { __index = _G })
  env.Engine = setmetatable(engine, { __index = anything() })
  engine.GetCurrentMap = function()
    return map
  end
  engine.CurrentSessionMode = function()
    return 1
  end
  engine.DvarInt = function(_, name)
    return dvars[name] or 0
  end
  engine.DvarBool = function(_, name)
    return dvars[name] == 1
  end
  engine.DvarString = function(_, name)
    return tostring(dvars[name] or 0)
  end
  engine.SetDvar = function(name, value)
    dvars[name] = value
  end
  env.CoD.OptionsUtility = {
    CreateDvarSettings = function(_, name, _, _, dvar)
      return { name = name, dvar = dvar }
    end,
  }
  env.DataSourceHelpers = {
    ListSetup = function(name, get_items)
      sources[name] = get_items
      return {}
    end,
  }
  local no_items = {
    CreateDvarSettings = function()
      return {}
    end,
  }
  env.BoiiiSettingValues = {
    AddCurrent = function() end,
    CreateDecimalSetting = function(_, name, _, _, dvar)
      return { name = name, dvar = dvar }
    end,
  }
  env.BoiiiFpsSettings = no_items
  env.BoiiiLodSettings = no_items

  local chunk = assert(loadfile(path))
  setfenv(chunk, env)()
  -- C++ removes it again once the scripts are loaded
  engine.IsBOIIIGuest = nil
  return sources, dvars
end

local function describe(sources, tabs_name)
  local tabs, options = {}, {}
  for _, item in ipairs(sources[tabs_name](0)) do
    local source = item.properties.dataSourceName
    if source then
      table.insert(tabs, item.models.tabName)
      for _, option in ipairs(sources[source] and sources[source](0) or {}) do
        options[option.name] = option.dvar
      end
    end
  end
  return table.concat(tabs, " "), options
end

local REMOVED_DVARS = {
  "boiii_allowCheats",
  "boiii_tweakGod",
  "boiii_tweakNoclip",
  "player_sustainAmmo",
  "g_speed",
  "bg_gravity",
  "timescale",
  "boiii_fullLogs",
  "boiii_logScriptErrors",
}

local function offers(options, dvar)
  for _, value in pairs(options) do
    if value == dvar then
      return true
    end
  end
  return false
end

local TWEAKS = "data/ui_scripts/tweaks/__init__.lua"
local SETTINGS = "data/ui_scripts/quick_settings/__init__.lua"

-- boiii.exe, including older ones that don't know about editions
local sources, dvars = load_menu(TWEAKS, "mp_test", {})
local tabs, tweaks = describe(sources, "BoiiiGameTweaksTabs")
assert(tabs == "CHEATS MOVEMENT VISUALS", tabs)
assert(dvars.boiii_tweakGod == 0 and dvars.boiii_tweakNoclip == 0)
sources = load_menu(SETTINGS, "core_frontend", {})
local settings
tabs, settings = describe(sources, "BoiiiQuickSettingsTabs")
assert(tabs == "STATS VIDEO GAME CINEMATICS XP CONSOLE", tabs)
for _, dvar in ipairs(REMOVED_DVARS) do
  assert(offers(tweaks, dvar) or offers(settings, dvar), dvar)
end
local host_settings = settings

-- boiii-client.exe
sources, dvars = load_menu(TWEAKS, "mp_test", { IsBOIIIGuest = true })
assert(dvars.boiii_tweakGod == nil and dvars.boiii_tweakNoclip == nil)
assert(not sources.BoiiiGameTweaks and not sources.BoiiiGameTweaksMovement)
tabs, tweaks = describe(sources, "BoiiiGameTweaksTabs")
assert(tabs == "VISUALS", tabs)
sources = load_menu(SETTINGS, "core_frontend", { IsBOIIIGuest = true })
assert(not sources.BoiiiQuickSettingsConsole)
tabs, settings = describe(sources, "BoiiiQuickSettingsTabs")
assert(tabs == "STATS VIDEO GAME CINEMATICS XP", tabs)
for _, dvar in ipairs(REMOVED_DVARS) do
  assert(not offers(tweaks, dvar) and not offers(settings, dvar), dvar)
end

-- Every other setting is still there
assert(offers(tweaks, "cg_drawGun") and offers(tweaks, "cg_fov_default"))
for name, dvar in pairs(host_settings) do
  local removed = false
  for _, value in ipairs(REMOVED_DVARS) do
    removed = removed or value == dvar
  end
  assert(removed or settings[name] == dvar, name)
end

print("All UI script edition tests passed")
