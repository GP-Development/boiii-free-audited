# Design: campaign save sync over the local network

**Status: proposed. None of this is built.**

## What was chosen

- PCs exchange campaign saves themselves, over the local network only.
- Each launcher name has its own campaign saves.
- When two PCs differ, the player is asked, and the old save is backed up.

## Which files hold campaign progress

From a file listing on one Windows PC. All are in `boiii_players\user\`, which
this client writes itself (`bdStorage`):

| File                           | Bytes seen | Changed in the last session |
| :----------------------------- | ---------: | :-------------------------- |
| `cp_savegame_online`           |      2,415 | Yes                         |
| `stats_cp`                     |        642 | Yes                         |
| `loadouts_cp`                  |        252 | Yes                         |
| `cp_nightmare_savegame_online` |        189 | No                          |
| `stats_cp_nightmare`           |        141 | No                          |

The `*_cp_*.cgp` files directly in `boiii_players` did not change, so they are
left out. This rests on timestamps. The copy test below has to confirm it.

## Not known yet

**Whether these files are enough, and load under another identity.** Each PC has
its own identity key. Copy the five files to a second PC by hand, after backing
up its `boiii_players`, and check that the progress and checkpoint load. Network
code should wait for this.

## Saves per name

- The folder is the SHA-256 of the lower-case name, not the name itself. A name
  may hold any printable ASCII, including `\`, `/` and `..`, which must never
  become part of a path. Lower case, because Windows ignores case.
- Only campaign files move into the folder. Settings, binds and server lists
  stay shared.
- The first start copies the current saves to the current name. It does not move
  or delete them.

## Security

**The risk that matters most:** the game's own code reads save files, and it is
closed source. A crafted save could exploit a fault in it and run code on the
PC. Sync must therefore only take files from a PC you have paired with, and that
protection is only as good as the paired PC.

| Threat                              | Measure                                                                        |
| :---------------------------------- | :----------------------------------------------------------------------------- |
| A stranger sends a save             | Pairing is required. Everything else is dropped before it is parsed            |
| Someone uses your name              | The name only picks the profile. It never grants access                        |
| Guessing the key from captured data | The key is 128 random bits made by the game, not a password a person chose     |
| Reading or changing saves in flight | AES-256-GCM, with fresh keys for each session                                  |
| Replaying an old transfer           | Both sides add a random nonce to the session keys                              |
| A file written outside the folder   | No paths are sent. The sender names an entry in a fixed list of campaign files |
| Oversized or endless transfers      | At most 64 KiB a file, one transfer at a time, timeouts and rate limits        |
| Losing progress                     | Write to a temporary file, check its hash, back up the old save, then replace  |
| Traffic leaving the network         | All sockets go through `lan_socket`, which refuses other addresses             |

### Pairing

The first PC creates the key and shows it. You type it into the second PC once.
It is stored in `%LOCALAPPDATA%\boiii\user`, which is not copied with the game.
Anyone who can read that folder can sync with you. Deleting the key unpairs.

`net_password` is not reused. People choose it, so it can be guessed from
captured traffic (see [firewall.md](../firewall.md#network-password)).

### When it runs

- Off until a PC is paired.
- Only while the player has the sync screen open on **both** PCs. Nothing
  listens for saves in the background.
- Only at the main menu, never during a mission.
- Nothing is replaced until the player confirms, after seeing both dates.

## Order of work

1. Do the copy test.
2. Saves per name, with tests for the folder naming and the first-start copy.
3. Pairing and the encrypted transfer, as code free of Windows and game headers
   in `src/common/utils`, so that `tests/` covers it. Include tests for changed,
   replayed, cut off and oversized messages.
4. The sync screen.
5. A test on two PCs with a network capture, using copies of the saves.
