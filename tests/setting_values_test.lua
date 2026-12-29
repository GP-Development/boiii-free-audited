-- Run from the repository root:
-- lua5.1 tests/setting_values_test.lua
--
-- Checks the shared helpers of the settings menus, and that the tweaks menu
-- knows whether god mode and noclip are on, with stand-ins for the game.

local dvars, sources, sets = {}, {}, 0
local env = setmetatable({
  UpdateInfoModels = function() end,
  DataSources = {},
  DataSourceHelpers = {
    ListSetup = function(name, get_items)
      sources[name] = get_items
      return {}
    end,
  },
  Engine = {
    DvarString = function(_, name)
      return dvars[name] and tostring(dvars[name]) or ""
    end,
    SetDvar = function(name, value)
      dvars[name] = value
      sets = sets + 1
    end,
  },
}, { __index = _G })
setfenv(assert(loadfile("data/ui_scripts/setting_values/__init__.lua")), env)()
local values = env.BoiiiSettingValues

-- Whole numbers
local list = { 65, 70, 85 }
assert(not values.AddCurrent(list, 70) and #list == 3)
assert(values.AddCurrent(list, 83) and table.concat(list, " ") == "65 70 83 85")
assert(not values.AddCurrent(list, nil))

-- Decimals
local function selected(id)
  local result
  for _, item in ipairs(sources[id]()) do
    if item.properties.selectIndex then
      assert(not result)
      result = item
    end
  end
  return result
end
local function create(value)
  dvars.scale = value
  return values.CreateDecimalSetting(0, "Scale", "", "test", "scale", values.FOV_SCALES)
end
for _, option in ipairs(values.FOV_SCALES) do
  create(option.value)
  assert(selected("test").properties.value == option.value)
end
-- As the game stores it. Showing the menu doesn't change it.
create("0.800000012")
sets = 0
local item = selected("test")
assert(item.properties.value == 0.8)
item.properties.action(nil, item.properties)
assert(sets == 0 and dvars.scale == "0.800000012")
-- Set outside the menu
create(1.33)
assert(selected("test").models.text == "1.33 (Custom)")
-- Choosing another one and going back
local options = sources.test()
options[1].properties.action(nil, options[1].properties)
assert(dvars.scale == 0.5 and selected("test").properties.value == 0.5)
create(1)
assert(selected("test").models.text == "1.0 (Default)" and selected("test").properties.default)

-- God mode and noclip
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
local active = { god = false, noclip = false }
local executed = {}
local tweaks = setmetatable({
  CoD = anything(),
  LUI = { createMenu = {} },
  Enum = anything(),
  Dvar = {},
  require = function() end,
  UpdateInfoModels = function() end,
  DataSources = {},
  DataSourceHelpers = env.DataSourceHelpers,
  BoiiiSettingValues = values,
  game = {
    isgodactive = function()
      return active.god
    end,
    isnoclipactive = function()
      return active.noclip
    end,
  },
}, { __index = _G })
tweaks.CoD.OptionsUtility = {
  CreateDvarSettings = function(_, _, _, _, dvar, options, _, action)
    return { dvar = dvar, options = options, action = action }
  end,
}
tweaks.Engine = setmetatable({
  GetCurrentMap = function()
    return "mp_test"
  end,
  GetClientNum = function()
    return 0
  end,
  DvarInt = function(_, name)
    return tonumber(dvars[name]) or 0
  end,
  DvarBool = function(_, name)
    return dvars[name] == 1
  end,
  DvarString = env.Engine.DvarString,
  SetDvar = env.Engine.SetDvar,
  Exec = function(_, command)
    table.insert(executed, command)
  end,
}, { __index = anything() })
dvars.boiii_allowCheats = 1
setfenv(assert(loadfile("data/ui_scripts/tweaks/__init__.lua")), tweaks)()

local function get(dvar)
  for _, setting in ipairs(sources.BoiiiGameTweaks(0)) do
    if setting.dvar == dvar then
      return setting
    end
  end
end
local function choose(dvar, value)
  get(dvar).action(nil, { value = value }, 0, dvar)
end
local function shown(dvar)
  for _, option in ipairs(get(dvar).options) do
    if option.default then
      return option.value
    end
  end
end

-- Turned on in the console: the menu shows it, and "enabled" leaves it on
active.god = true
assert(shown("boiii_tweakGod") == 1)
choose("boiii_tweakGod", 1)
assert(#executed == 0)
choose("boiii_tweakGod", 0)
assert(#executed == 1 and executed[1] == "god")
-- The game hasn't run it yet, so the choice counts and isn't sent twice
assert(shown("boiii_tweakGod") == 0)
choose("boiii_tweakGod", 0)
assert(#executed == 1)
active.god = false
assert(shown("boiii_tweakGod") == 0)
-- Ended by dying
active.noclip = true
assert(shown("boiii_tweakNoclip") == 1)
active.noclip = false
assert(shown("boiii_tweakNoclip") == 0)
choose("boiii_tweakNoclip", 1)
assert(#executed == 2 and executed[2] == "noclip")
-- Turning cheats off ends both without sending a command
choose("boiii_allowCheats", 0)
assert(#executed == 2 and dvars.boiii_tweakGod == 0 and dvars.boiii_tweakNoclip == 0)

print("All setting value tests passed")
