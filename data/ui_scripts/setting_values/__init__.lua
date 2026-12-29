-- Shared by the BOIII SETTINGS and GAME TWEAKS menus. A menu that can't find the
-- current value among its options shows the first one instead and overwrites the
-- setting with it, so both helpers make sure that the current value is listed.
BoiiiSettingValues = {}

-- Adds a value that was set outside the menu to a list of whole numbers
function BoiiiSettingValues.AddCurrent(values, current)
  if type(current) ~= "number" then
    return false
  end
  for _, value in ipairs(values) do
    if value == current then
      return false
    end
  end
  table.insert(values, current)
  table.sort(values)
  return true
end

BoiiiSettingValues.FOV_SCALES = {}
for _, scale in ipairs({ 0.5, 0.6, 0.7, 0.75, 0.8, 0.85, 0.9, 0.95, 1, 1.05, 1.1, 1.15, 1.2, 1.5, 2 }) do
  table.insert(BoiiiSettingValues.FOV_SCALES, {
    option = scale == 1 and "1.0 (Default)" or tostring(scale),
    value = scale,
  })
end

-- The game stores decimals less precisely than Lua does
local function isSame(a, b)
  return math.abs(a - b) < 0.001
end

-- Like CoD.OptionsUtility.CreateDvarSettings, which reads the dvar as a whole
-- number and so can't find 0.8 or 1.5. onChange gets the dvar's name and value.
function BoiiiSettingValues.CreateDecimalSetting(controller, name, description, id, dvar, options, onChange)
  local current = tonumber(Engine.DvarString(nil, dvar) or "") or 1
  local items = {}
  local found = false
  for _, option in ipairs(options) do
    found = found or isSame(option.value, current)
    table.insert(items, option)
  end
  if not found then
    table.insert(items, { option = string.format("%g (Custom)", current), value = current })
    table.sort(items, function(a, b)
      return a.value < b.value
    end)
  end

  local function choose(_, itemModel)
    UpdateInfoModels(itemModel)
    local value = tonumber(Engine.DvarString(nil, dvar) or "")
    if value and isSame(value, itemModel.value) then
      return
    end
    Engine.SetDvar(dvar, itemModel.value)
    if onChange then
      onChange(dvar, itemModel.value)
    end
  end

  DataSources[id] = DataSourceHelpers.ListSetup(id, function()
    -- The list can be made again after another option was chosen
    local selected = tonumber(Engine.DvarString(nil, dvar) or "") or current
    local list = {}
    for index, item in ipairs(items) do
      table.insert(list, {
        models = { text = item.option },
        properties = {
          title = name,
          desc = description,
          value = item.value,
          default = item.value == 1,
          action = choose,
          selectIndex = isSame(item.value, selected),
          loopEdges = false,
          first = index == 1 or nil,
          last = index == #items or nil,
          showChangeIndicator = function(properties)
            return properties.default ~= true
          end,
        },
      })
    end
    return list
  end, nil, nil, nil)

  return {
    models = { name = name, desc = description, optionsDatasource = id },
    properties = { revert = function() end },
  }
end
