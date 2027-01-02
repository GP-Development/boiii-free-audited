-- The game marks some Multiplayer modes as hidden, which keeps them out of the
-- Change Game Mode menu. This reports the ones listed below as standard.
-- To take a mode out of the menu again, delete its line. The mode itself stays.
local SHOWN_MODES = {
  sas = true, -- Sticks & Stones
  prop = true, -- Prop Hunt
  infect = true, -- Infected
  sniperonly = true, -- Sniper Only
}

if Engine.GetCurrentMap() ~= "core_frontend" then
  return
end

local getGametypesBase = Engine.GetGametypesBase

Engine.GetGametypesBase = function(...)
  local modes = getGametypesBase(...)
  if type(modes) == "table" then
    for _, mode in pairs(modes) do
      if mode.category == "hidden" and SHOWN_MODES[mode.gametype] then
        mode.category = "standard"
      end
    end
  end
  return modes
end
