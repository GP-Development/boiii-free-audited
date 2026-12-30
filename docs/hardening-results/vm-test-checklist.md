# Checklist for the VM test

This is [test-in-isolated-vm](../hardening-tasks/test-in-isolated-vm.md),
adapted to what the hardening changed. All of that code was checked by reading
it, by compiling and linking it for Windows, and by small tests where the game
isn't needed. **None of it has run in the game yet**, so expect to find
mistakes, and don't use a build outside a VM before parts 1 to 3 pass.

Stop at the first failed step in part 2, and write down the message. Later steps
mean little if the game doesn't start.

## 1. Prepare

- [ ] Get a build as described in [building.md](../building.md), and check its
      hashes. Write down the commit from `BUILD-INFO.txt`.
- [ ] Create two Windows VMs, A and B, without shared folders, a shared
      clipboard or personal files. Both need Steam and the game.
- [ ] Install the build and its `data` folder on both, as described in
      [installing-data.md](../installing-data.md). Every PC needs the same
      build: the messages between them changed, so older builds can't join.
- [ ] Set Steam to offline mode, then connect both VMs to a private virtual
      network with no internet.
- [ ] Take a snapshot of both.
- [ ] Record the traffic with Wireshark outside the VMs, and the activity of
      `boiii.exe` with Process Monitor inside A.

## 2. Does it start

These parts depend on addresses inside the game's exe, where a mistake usually
means a crash at startup.

- [ ] The launcher window opens. Its text and buttons fit at 100% and 150%
      display scaling, also after dragging it to a monitor with another scaling.
- [ ] The player name, launch options, color and screen effects are still there
      after closing and reopening it. The name and options are saved by
      **Launch**, the other two as soon as they change.
- [ ] The list of installed mods and maps shows what is on the disk, including
      an item subscribed to in Steam.
- [ ] The maps of the game and the installed DLC are in that list too, with the
      right titles, and maps of DLC that isn't installed are not. **ADDED ONLY**
      hides them, also together with MAPS or MODS.
- [ ] Using only the keyboard, Tab and the arrow keys reach every control and it
      is always clear which one is selected. Space switches an option on or off,
      and the line at the bottom explains it. Enter launches and Esc exits.
- [ ] A map whose title in `workshop.json` is `%s%n ## ###x` shows exactly that
      text.
- [ ] An item without a file in `previews_steam`, `previews_mods` or
      `previews_usermaps` inside `%LOCALAPPDATA%\boiii\cache` shows
      `[ NO SIGNAL ]`. After the game has reached its main menu once, its
      picture is there.
- [ ] Turn on **Keep launcher open**, delete `cache\official_previews` and every
      other folder in `cache` with `previews` in its name, and launch. The cards
      show `[ NO SIGNAL ]`. Wait for the game's main menu, then click the
      launcher: the pictures appear without restarting it. While neither window
      is touched, Process Monitor shows no repeated file access by the launcher.
- [ ] After the game has reached its main menu without a mod loaded, the console
      says how many map pictures it saved, and `cache\official_previews` holds a
      PNG with the right picture and colors for each installed official map. The
      launcher then shows them. The next start saves nothing.
- [ ] Delete `cache\official_previews` and repeat that with DXVK's `d3d11.dll`
      next to the game's exe and with ReShade. Neither is loaded any more, as
      system DLLs only come from Windows' own folder. The game must not crash.
      The console may say that it could not save pictures, or that the game has
      none loaded, but every PNG it does save is right.
- [ ] An added map in a folder named `usermaps\zm_zod` with its own picture does
      not change the picture of Shadows of Evil.
- [ ] Copy a mod to `mods\copycat`, give it another picture, and set the
      `PublisherID` in its `workshop.json` to the number of an item subscribed
      to in Steam. After a game start, the launcher shows each with its own
      picture, and the Steam item still has its own in the game's Mods and
      Workshop menus. The copycat may show the Steam item's picture there,
      because the menus only know its ID.
- [ ] A Steam item whose `PublisherID` is not its folder number, and an added
      map or mod with a `PublisherID` that no other item has, show their picture
      in the launcher and in the game's menus.
- [ ] With the launcher and the game closed, replace cached previews of added
      items with a text file, a cut-off PNG, a PNG of 4000x4000 pixels, a file
      over 4 MiB, and a link to a good PNG made with `mklink`. Each shows
      `[ NO SIGNAL ]` and the launcher keeps working. After the game has reached
      its main menu, each has its picture back, the file that the link pointed
      to is unchanged, and no `.tmp` file is left.
- [ ] **Launch** starts the game and it reaches the main menu. If it doesn't,
      suspect the hooks in `patch_unsafe_lua_functions` first, above all the two
      `require` loaders. Their addresses are not verified.
- [ ] With another version of the game's exe, it stops with a message about
      verifying the game files. Use a copy of the game folder for this.
- [ ] After the first start, change one byte in the middle of a copy of
      `BlackOps3.exe` and start that copy's folder. It stops with a message that
      the file has changed. With the original file it starts again.
- [ ] Note every `The game can use ... which has no check of its own` line in
      the console. Sound, video, controllers and the text overlay still work:
      Windows DLLs now only load from Windows' own folder.
- [ ] Clicking a link in the menus shows its address and opens no browser.
- [ ] After starting the game from the launcher without changing an option, a
      question in the game's overlay still appears and its buttons work, for
      example the one in part 4 before B follows A. The launcher and the overlay
      use the same drawing library in one process.
- [ ] The Social, Mods, Workshop and server browser menus open without a Lua
      error.
- [ ] With **No console window**, **Developer console**, **Full console log**
      and **Allow cheats** all off, the `~` key does nothing in the menu and in
      a match, also with a mod loaded and with another keyboard layout. The
      console window shows messages but takes no text.
- [ ] In that same match, `god`, `noclip`, `give all`, `g_speed 500` and
      `player_sustainAmmo 1` can't be used. To try them, start once with only
      **Developer console** on: each is refused.
- [ ] Turn on **Allow Cheats** in the game's settings and restart the game from
      the launcher with it off. It is off again.
- [ ] With **Developer console** on, `~` opens the console and the console
      window takes commands. With **Allow cheats** on, `god` works. Turning it
      off during a match puts speed, gravity and ammo back to normal.
- [ ] In a match you host with a second player, both use `god` and `noclip`.
      Turn **Allow Cheats** off. Both can be hurt again and no longer fly.
- [ ] Type `god` in the console, then open the tweaks menu. **God Mode** shows
      enabled, and disabling it works. Do the same with `noclip`.
- [ ] For each of **Skip intro videos**, **Skip all cinematics**, **Skip forest
      video**, **Ultrawide menus** and **Full console log**: first turn it off
      in the game's settings. Launch with it on, play for a minute, and launch
      with it off. It is off again, also in `boiii-client.exe`. Then turn it on
      in the game's settings and restart. It stays on.
- [ ] Choose fullscreen and vsync. Launch with **Safe mode**: the game starts in
      a window. Launch without it: fullscreen and vsync are back. Repeat with
      `boiii_players/user/config.cfg` renamed, as on a first start.
- [ ] Every **FPS Color** and **Ping Color** works and is still chosen after a
      restart. **FOV Scale** 0.8 and **Game Speed** 1.5x are still chosen after
      opening their menus again.
- [ ] Turn on **Log Script Errors** in `boiii.exe`. `boiii-client.exe` doesn't
      log them.

## 3. Does it stay on the local network

- [ ] Stay in the menu for 10 minutes, then exit. Wireshark shows no packet from
      `boiii.exe` to an address outside the private network.
- [ ] There is no DNS request for `ezz.lol`, `demonware.net`, `github.com`,
      `archive.org` or a Steam Workshop address. The console may say that a
      lookup was refused. That is the block working.
- [ ] Process Monitor shows writes only in the game folder,
      `%LOCALAPPDATA%\boiii` and the temp folder, and no new program started.
- [ ] With Steam running, no Steam overlay appears, and Process Monitor shows
      that `boiii.exe` loads no `steamclient64.dll` or
      `gameoverlayrenderer64.dll` by itself.
- [ ] Give VM A internet access and repeat the first two checks. This matters
      most: only now would forgotten code get an answer. Take the access away
      again afterwards.

## 4. Playing together

- [ ] Multiplayer: A hosts a match and B joins by IP address. Play for 10
      minutes.
- [ ] The same in Zombies and in campaign co-op.
- [ ] Voice chat works in both directions.
- [ ] With the party closed, B can't join the party. After `party_open`, it can.
- [ ] A joins a server while B is in its party. B is asked before it follows,
      and stays where it is after **No**.
- [ ] Change the map while B is connected. B stays in the game.
- [ ] A removes B with **Kick players**. B can't remove A.
- [ ] Set `net_password` on A. B can join only with the same password. Search
      the Wireshark capture for the password: it must not be in there.
- [ ] B finds A in the server browser without typing an address, also when it is
      opened from the Play Local menu. After A sets **Visible on Local Network**
      (`sv_lanDiscoverable`) to disabled, B no longer finds it, but can still
      join by IP address.
- [ ] Give A a second network adapter in another local network. B can still find
      and join A through the first one, without `Bad signature`.
- [ ] B and a third player in A's party see each other's names and emblems.
- [ ] Repeat the first test with [the firewall rules](../firewall.md) in place.

## 5. Maps and mods

- [ ] A custom map that both have, one from `usermaps` and one from Steam's
      folder, loads for both.
- [ ] B lacks the map. B gets a message that names it, and nothing is
      downloaded.
- [ ] B has another version of the map. B gets a message about the versions.
- [ ] Without a trust file, a mod, a map in `usermaps` and a Steam Workshop map
      are all refused with a message that says how to trust them, from the menus
      and when joining a host that runs one. The game stays usable afterwards.
- [ ] After following [trusting-mods.md](../trusting-mods.md), each of them
      loads, and a mod that uses files or DLLs can use them.
- [ ] Change one byte in one of its files. The mod is refused again, and other
      trusted ones still load.
- [ ] Note every `Blocked a script's console command` line in the console, with
      the map it came from. These show whether the short list of allowed
      commands breaks a map you care about.

## 6. The client version

Parts 1 to 5 are about `boiii.exe`. These steps are for `boiii-client.exe` on VM
B, with `boiii.exe` on VM A unless a step says otherwise. In every step, no
console may open, not even for a moment, and nothing on screen may point to a
missing cheat or console option.

### Start and launcher

- [ ] The file's **Properties > Details** say `BOIII Free Audited Client` and
      `boiii-client.exe`. So do the launcher's title and its entry in the
      taskbar. Those of `boiii.exe` are as before.
- [ ] The launcher has no **Allow cheats**, **Developer console**, **No console
      window** or **Full console log**, and no gap, heading or note where they
      would be. Tab and the arrow keys reach every control. It looks right at
      100% and 150% scaling.
- [ ] The game starts from the launcher and with `-launch`, and reaches the main
      menu without a console window.
- [ ] `%LOCALAPPDATA%\boiii\logs\boiii-client.log` has messages of this start.
      After a second start, the first one's are in `boiii-client.old.log`.
- [ ] Start it twice at the same time, or with the log open in Notepad. It still
      starts.

### No cheats and no console

Start a private match in each step. Press `~`, also with another keyboard
layout, and look for changes in speed, gravity, ammo and health.

- [ ] Start with each of these: `-cheats`, `-enable-cheats`, `--cheats`,
      `-console`, `-noconsole`, `-nologs`, `-fulllogs`, `-headless`, and all of
      them together. Try them with `-launch` and through the launcher. Each
      start is the same as one without them.
- [ ] `-dedicated` starts the normal game. In a copy of the game folder that has
      `BlackOps3_UnrankedDedicatedServer.exe` but not `BlackOps3.exe`, it
      doesn't start a server either.
- [ ] Start with `+set sv_cheats 1`, `+set g_speed 500`,
      `+set player_sustainAmmo 1` and `+set timescale 2` together. All are
      normal in the match.
- [ ] Put `set sv_cheats 1`, `set g_speed 500`, `bind F5 "god"`,
      `bind F6 "noclip"` and `bind F7 "toggleconsole"` in a config and load it
      with `+exec`. Then put the same lines in the saved config of the game. The
      keys do nothing. **Watch F7 closely:** the code closes the console again
      on the next frame, so write it down if you see it flash.
- [ ] Set `launchOptions` and `clientLaunchOptions` in `properties.json` to
      `cheats console noconsole fulllogs`. Nothing changes.
- [ ] A UI script that calls `Engine.ShowExternalConsole()`,
      `Engine.SetDvar("sv_cheats", 1)`, `Engine.SetDvar("boiii_allowCheats", 1)`
      and `Engine.Exec(0, "god")` opens nothing and turns nothing on. In a mod's
      script, `Engine.IsBOIIIGuest` is nil.
- [ ] The same start under Wine, if you use it, opens no console.

### Menus

- [ ] **BOIII SETTINGS** has no **Console** tab, and **Game** has no **Allow
      Cheats** or **Game Speed**. The other tabs work, also with the shoulder
      buttons of a controller.
- [ ] In a match you host, the tweaks menu opens on **Visuals**, its only tab,
      and those settings work.
- [ ] Resetting the Black Market says that items are removed.
- [ ] The rest of the hosting menus are the same as in `boiii.exe`.

### Playing together

- [ ] B finds and joins A's match in the server browser, in Multiplayer, Zombies
      and campaign co-op. Then A joins a match that B hosts.
- [ ] B joins a dedicated server that A runs with `boiii.exe -dedicated`.
- [ ] A sets its own speed and gravity with **Allow cheats** on. B stays in the
      match and moves normally, without stutter or being pulled back.
- [ ] A sets `net_password`. B can join with `+set net_password "the password"`
      and not without. The password is not in B's log file or in the Wireshark
      capture.
- [ ] Repeat parts 3 and 5 with `boiii-client.exe`. For part 5, look for the
      messages in the log file.

### Both on one PC

- [ ] Choose options in the launcher of `boiii.exe`, including **Developer
      console** and **Full console log**, and launch. Launch `boiii-client.exe`
      with other options and close it. All choices in `boiii.exe` are still
      there, and the other way around.
- [ ] After that, part 2 still passes for `boiii.exe`: cheats and the console
      work when they are turned on, and stay away when they are off.
- [ ] Make the game crash, for example by ending it in a debugger with an access
      violation. The log file ends with the last messages.

## 7. Finish

- [ ] Write down what failed, with the commit and the console output, or the log
      file of `boiii-client.exe`.
- [ ] Go back to the snapshots.

A pass describes this one build. Repeat parts 2 and 3 after every change to the
code.
