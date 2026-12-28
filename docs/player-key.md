# Your player key

Your player ID (XUID) comes from a private key on your PC. When you join a game,
your PC signs a random number from the host with that key, which proves that the
ID is yours. Whoever has the key can play as you.

## Where it is

In `%LOCALAPPDATA%\boiii\user`:

| Files                                        | Used for                           |
| -------------------------------------------- | ---------------------------------- |
| `ezz-private.key`, `ezz-private.key.bak`     | You                                |
| `ezz-private-1.key`, `ezz-private-1.key.bak` | The second controller              |
| `ezz-private-alias.key` and its `.bak`       | You, when started with `-alias`    |
| `ezz-private-alias-1.key` and its `.bak`     | The second controller, same option |
| `ezz-public*.key`                            | Not secret, written at every start |

Each `.bak` is a copy of the `.key` next to it. If the `.key` is gone or
damaged, the game puts it back from the `.bak`.

The keys are not encrypted. Any program that runs under your Windows account can
read them. Never share them or put them in a bug report.

## Replace a key from an older build

Older builds calculated the key from details of your PC, such as its hardware ID
and the serial number of drive C. Any program that can read those can calculate
the same key. New keys are random.

**The game keeps using the key it finds, so an old key stays until you replace
it.** Do this on every PC that ran an older build:

1. Install the new build first. An older build would calculate the old key
   again.
2. Close the game.
3. Copy `boiii_players` in the game folder somewhere safe. It holds your stats,
   and they are not stored by player ID, but the game's own code was not checked
   for this.
4. Move the `.key` **and** the `.bak` out of the way. If you leave the `.bak`,
   the old key comes back. In PowerShell:

   ```powershell
   $user = "$env:LOCALAPPDATA\boiii\user"
   $old = "$env:LOCALAPPDATA\boiii\old-keys"
   New-Item -ItemType Directory -Path $old
   Move-Item -Path "$user\ezz-private*" -Destination $old
   ```

   This replaces the keys of the second controller and `-alias` too.

5. Start the game. It makes new keys. The console command `localXuid` shows your
   new ID.
6. Check your stats. When all is well, delete the `old-keys` folder.

Don't move the keys to a folder that is synced online, such as OneDrive.

To go back, close the game and move the old files back over the new ones.

Other players and servers see you as a new player. Anything they keep by player
ID, such as a server's logs or a script's saved scores, stays with the old ID.

## Keep a copy

A lost key can't be made again. If you want to keep your player ID after
reinstalling Windows, keep a copy of the `ezz-private*` files somewhere only you
can read. Don't use one key on two PCs, because they would have the same ID.

## "Your player key can't be read"

The game found key files but could not load them, and stopped rather than write
over them. Another program may have them open, or your account may not be
allowed to read them. If they are damaged, put back your own copy. Without one,
move both files away as described above to get a new key and a new player ID.
