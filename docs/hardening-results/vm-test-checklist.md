# Checklist for the VM test

A short version of
[test-in-isolated-vm](../hardening-tasks/test-in-isolated-vm.md).

## Results so far

The maintainer ran a build on a spare, low-importance computer, not a VM:

- The version that was tried works.
- Changes to the computer were recorded, and nothing hazardous was detected.

The commit, the program (`boiii.exe` or `boiii-client.exe`) and the exact checks
were not written down here, so no box below is ticked. The result covers only
that build.

## Setup

- [ ] Use a VM or a spare PC with no personal files or saved accounts you care
      about. Note the commit from `BUILD-INFO.txt` and check the hashes
      ([building.md](../building.md)).
- [ ] Disconnect it from the internet. A second PC on a private network is
      needed for the multiplayer checks.
- [ ] Take a snapshot or backup, so you can go back.

## Network

- [ ] Capture the traffic from another machine or the router (Wireshark) through
      startup, 10 minutes in the menu and a match. `boiii.exe` sends nothing
      outside the private network and looks up no internet names.
- [ ] Repeat with internet access on, then turn it off again. Forgotten code can
      only get an answer now.

## Files and programs

- [ ] Process Monitor shows writes only in the game folder,
      `%LOCALAPPDATA%\boiii` and the temp folder, and no new program started.
- [ ] No `steamclient64.dll` or `gameoverlayrenderer64.dll` is loaded.

## Protections

- [ ] An untrusted mod and map are refused. After
      [trusting them](../trusting-mods.md) they load. After changing one byte,
      they are refused again.
- [ ] With `net_password` set, only the right password gets in, and it doesn't
      appear in the capture.
- [ ] A changed copy of `BlackOps3.exe` is refused.
- [ ] With **Allow cheats** and **Developer console** off, `~` and cheats do
      nothing.

## It works

- [ ] The launcher opens and the game reaches the main menu without errors.
- [ ] A second PC can find and join a match, in the modes you play.
- [ ] If you use `boiii-client.exe`: it starts and joins, and `-console` and
      `-cheats` change nothing.

Repeat the network and startup checks after every change to the code.
