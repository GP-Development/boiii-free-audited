# Trusting Mods and Maps

The game loads a mod or custom map only if you have added it to a trust file on
your PC. This also covers Steam Workshop items, and the map or mod of a host you
join. The maps that belong to the game always work.

The reason: loading one is like running a program. Its files are read by the
game's own old code, which checks them badly, and its Lua scripts can open
files, run programs and load DLLs.

Nothing in the game can add a mod for you: there is no prompt and no launch
option.

> [!WARNING]
>
> **A trusted mod is not sandboxed.** It can run programs, load DLLs and read,
> change or delete any file your Windows account can. Trust a mod only if you
> would also run an `.exe` from the same person.

## Before you trust a mod

When you load something that isn't in the trust file, a message like this
appears in the game and in the console, and nothing from it is loaded:

```
'1234567890' was not loaded, because you have not trusted it: there is no trust
file. A mod or map can take over your PC, so check who made it, then add it with
scripts/trust_mod.py. See docs/trusting-mods.md.
```

Don't add it just to make the message go away. First look at what you would be
trusting:

1. **Who made it?** Get it from the author's own Steam Workshop page. Be careful
   with re-uploads, and with items that changed owner.
2. **Does it contain programs?** The `hash` command below lists every program
   and DLL inside, even one with a harmless-looking name. A mod that needs a DLL
   should say what it is for.
3. **What do the scripts do?** Search any `.lua` files for `loadlib`, `popen`,
   `execute`, `FileIO` and `http`. Many mods keep their scripts inside `.ff`
   files, which you can't read this way.

You often can't check everything, so the first question matters most.

## Trust a mod

You need [Python](https://www.python.org/downloads/) 3.9 or newer and this
repository. Close the game, then open a terminal in the repository.

The mod's folder is one of these:

- `<game folder>\mods\<name>` for a mod
- `<game folder>\usermaps\<name>` for a map
- `<Steam library>\steamapps\workshop\content\311210\<number>` for an item you
  subscribed to in Steam

Use the folder itself, not the `zone` folder inside it.

1. Look at the folder without changing anything:

   ```
   python scripts/trust_mod.py hash "C:\Games\BO3\mods\some_mod"
   ```

2. Trust it. The label is only for you; without `--label`, it is the folder's
   name.

   ```
   python scripts/trust_mod.py add "C:\Games\BO3\mods\some_mod" --label "Some mod"
   ```

3. Start the game and load the mod. If it is still refused, the message says
   why.

The script only reads the folder. It never runs anything from it.

See what you trust, or stop trusting something:

```
python scripts/trust_mod.py list
python scripts/trust_mod.py remove "Some mod"
```

Restart the game after any change.

## On other PCs and servers

Trust is stored per Windows account, in `%LOCALAPPDATA%\boiii\trusted_mods.txt`.
Repeat the steps on every PC that plays the mod, and on the dedicated server
using the Windows account that runs it.

The first number that `hash` prints is the same wherever the files are the same.
Compare it between PCs to be sure that everyone has the same version.

## Why it stopped working

**The mod was updated.** Trust covers the exact files you added. If a single
byte changes, or a file is added, removed or renamed, the mod is refused again.
The author's account could have been stolen, so check what changed before you
run `add` again. Using the same label replaces the old entry.

**The mod saves into its own folder.** That changes its files, so it loses trust
the next time the game checks. Such a mod can't stay trusted.

**Something else is loaded with it.** For a trusted mod on a custom map, trust
the map too.

**You have Lua files in `<game folder>\boiii`.** No trust entry covers that
folder, so with any Lua file there, all mods and maps run without file access,
programs and DLLs. Move your own scripts to `%LOCALAPPDATA%\boiii\data`. The
game always treats that folder as its own, so never put a script there that you
would not trust.

**It changed while it was loaded.** Its scripts then lose file access, programs
and DLLs, and so does everything else until you restart the game.

**The folder contains a link.** The script and the game refuse symbolic links
and junctions, because the files behind them could be anywhere.

## What this does not protect against

- Anything a trusted mod or map does. The game can't tell a good one from a bad
  one; it only makes sure that you get exactly the files you decided to trust.
- The game hashes the files just before it loads them. A program that is already
  running on your PC could change them in between. For DLLs that gap is closed:
  the file is locked, checked again and then loaded. A trusted DLL can still
  load other DLLs that it needs.
- Windows can attach hidden extra data to a file ("alternate data streams"). The
  hash does not cover it.
- Hashing a large mod takes a while, so the game can pause when it loads trusted
  content.

## File formats

For anyone changing the code. `src/common/utils/folder_hash.cpp` and
`src/common/utils/trust_file.cpp` must match `scripts/trust_mod.py`. Check with
`sh tests/trust_test.sh`.

### Folder hash

The SHA-256 of these bytes. Numbers are unsigned, 64 bits, little-endian.

1. The text `boiii-folder-hash-v1` and a line feed
2. The number of files
3. For each file, in order of the bytes of its path:
   1. The length of its path in bytes
   2. Its path
   3. Its size in bytes
   4. The 32 raw bytes of the SHA-256 of its contents

A path is relative to the folder, in UTF-8, with `/` between the parts. Its case
and Unicode form stay exactly as on disk. Every file counts, whatever its type.
Empty folders don't.

A folder gets no hash if it, or anything in it, is a link or another kind of
reparse point, is not an ordinary file or folder, or can't be read. The same
goes for names that Windows can read in two ways: those that contain `\`, `:` or
a control character, end in a dot or a space, are not valid Unicode, or differ
from another path only in the case of the letters A to Z. The limit is 100,000
files.

### Trust file

ASCII text, at most 64 KiB, where every line ends in a single line feed:

```
boiii-trusted-mods 1
<hash> <size> <label>
```

- `<hash>`: the folder hash as 64 lowercase hex digits. No hash may appear
  twice.
- `<size>`: the total size of all files in bytes, up to 15 digits without
  leading zeros. It lets the game skip hashing content that can't match.
- `<label>`: 1 to 80 printable characters that don't start or end with a space.

If anything else is in the file, nothing is trusted.
