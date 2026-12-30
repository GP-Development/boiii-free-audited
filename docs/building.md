# Building

GitHub Actions is the only supported way to build `boiii.exe` and
`boiii-client.exe`, the [client version](../README.md#client-version). GitHub's
machines do the work, so you don't install any build tools. Every tool the build
downloads has a fixed version and is checked against a known SHA-256 hash before
it runs.

The workflow only builds. It has no secrets, its token can only read the
repository, and nothing is published or released.

## Turn on Actions in a fork

GitHub turns Actions off in new forks.

1. Open your fork on GitHub and select the **Actions** tab.
2. Read the notice and confirm that you want to enable workflows.
3. If the tab says Actions is disabled, go to **Settings > Actions > General**
   and allow it. To allow only what this project needs, choose the option to
   allow select actions, then allow actions created by GitHub.
4. On the same page, set **Workflow permissions** to **Read repository contents
   and packages permissions**.

## Build

1. Open the **Actions** tab and select **Build** on the left.
2. Select **Run workflow**, pick a branch, and confirm.
3. When the run finishes, open it and download **boiii-Release** from the
   **Artifacts** section, or **boiii-client-Release** for the client version.
   You must be signed in to GitHub.

A build also runs on every pull request. The **Debug** downloads are for finding
bugs, and the `-symbols` files are only for reading crash dumps.

Each zip contains:

- `boiii.exe` or `boiii-client.exe`
- `data/`: the files the client needs next to it
- `BUILD-INFO.txt`: the commit and tool versions used
- `SHA256SUMS.txt`: the SHA-256 hash of every other file in the zip

## Check the download

`SHA256SUMS.txt` comes in the same zip as the files, so on its own it only shows
that nothing was damaged. The run page shows the hashes of both programs and of
each `SHA256SUMS.txt` too. Compare with those.

1. Extract the zip and open PowerShell in that folder.
2. Run this, and compare both results with the summary on the run page. For the
   client version, change `boiii.exe` to `boiii-client.exe`:

   ```powershell
   Get-FileHash -Algorithm SHA256 boiii.exe, SHA256SUMS.txt
   ```

3. Check every file against the list:

   ```powershell
   foreach ($line in Get-Content SHA256SUMS.txt) {
       $hash, $file = $line -split ' [ *]', 2
       if ((Get-FileHash -Algorithm SHA256 -LiteralPath $file).Hash -ne $hash) {
           "MISMATCH: $file"
       }
   }
   ```

   No output means every file matches.

Do this before copying the files to other PCs. Two builds of the same commit can
have different hashes, so compare a download only with its own run.

## Two programs from one source

`premake5.lua` builds the code in `src/client` twice:

| Project  | Program            | Difference                  |
| -------- | ------------------ | --------------------------- |
| `client` | `boiii.exe`        | None                        |
| `guest`  | `boiii-client.exe` | Compiled with `BOIII_GUEST` |

The code says "guest" because "client" already means "the game, as opposed to
the dedicated server" there. `src/client/edition.hpp` holds the names and the
launch options that the client version doesn't have. `src/common` is compiled
once for both, so it can't use `BOIII_GUEST`.

How the client version keeps cheats and the console out:

- **Decided by the compiler:** the cheat setting, the launcher's cheat and
  console options and the console window are not in the program, so no option,
  saved file, menu or script can switch them on.
- **Launch options:** the removed ones are dropped before the command line is
  read, and the launcher doesn't pass them on.
- **The engine's own cheat switches** (`sv_cheats` and `dvar_cheats`) are forced
  off at startup and checked every frame, whatever `+set`, `+exec`, a config or
  a script does.
- **Dedicated servers** always take console commands, so it never becomes one,
  not even in a folder that only has the server's exe.
- **Scripts** find out which version they run in only while BOIII's own menus
  load. That only decides what the menus show, and protects nothing by itself.
- **The build checks the result:** it stops if texts that belong to the cheat or
  console options are in `boiii-client.exe`, or are missing from `boiii.exe`.

It is not an anti-cheat. Someone who changes the program can undo all of this,
and a host can't tell the versions apart, so a host must not rely on it.

These tests need no Windows and no game. `sh tests/run_all.sh` runs all of them
on Linux, and GitHub does so for every push and pull request
(`.github/workflows/tests.yml`). How to run a single one is at the top of the
file. Among them are:

- `tests/launcher_model_test.cpp`: the launcher's options, for both versions
- `tests/flags_test.cpp`: launch options, for both versions
- `tests/message_log_test.cpp`: the client version's log file
- `tests/ui_scripts_edition_test.lua`: the settings menus, for both versions
- `tests/setting_values_test.lua`: decimal settings, and god mode and noclip in
  the tweaks menu
- `tests/session_overrides_test.cpp`: launch options don't replace saved
  settings
- `tests/safe_path_test.cpp`: file paths from scripts can't reach other PCs or
  leave the output folder
- `tests/script_file_test.cpp`: which files a script may write, and how much
- `tests/client_dvars_test.cpp`: which settings a host may change on other PCs
- `tests/known_file_test.cpp`: a changed game exe is noticed
- `tests/lan_address_test.cpp`: which addresses count as local
- `tests/trust_test.sh`: the hash that decides whether a mod is trusted
- `tests/password_gate_test.sh`: the network password
- `tests/launcher_fonts_test.sh`: the launcher's fonts are the reviewed ones

## Pinned tools

Each hash below was worked out from the downloaded file and matched the SHA-256
published at the source shown.

| Tool         | Version | Used for              | Source                                                                                 |
| ------------ | ------- | --------------------- | -------------------------------------------------------------------------------------- |
| LLVM (clang) | 23.1.7  | Compiling and linking | [Release](https://github.com/llvm/llvm-project/releases/tag/llvmorg-23.1.7)            |
| Premake      | 5.0.0   | Creating build files  | [Release](https://github.com/premake/premake-core/releases/tag/v5.0.0)                 |
| Ninja        | 1.13.2  | Running the build     | [Release](https://github.com/ninja-build/ninja/releases/tag/v1.13.2)                   |
| StyLua       | 2.6.0   | Checking Lua style    | [Release](https://github.com/JohnnyMorganz/StyLua/releases/tag/v2.6.0)                 |
| clang-format | 22.1.8  | Checking C++ style    | [PyPI](https://pypi.org/project/clang-format/22.1.8/#files), a community build of LLVM |

SHA-256 of the exact file each one comes from:

```
3e54d03209f260e806a303304766ce1c8451b931f846fbfb94938416c632eac0  clang+llvm-23.1.7-x86_64-pc-windows-msvc.tar.xz
15e63506eed5dfd526b96c8e957a7feff2be6cfe70f46e353bfe4813b82e2fdc  premake-5.0.0-windows.zip
07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65  ninja-win.zip
a485f72bbfa22e4642e77a84b5edc2611a5cab7477b34e2e709dd8f78e919895  stylua-linux-x86_64.zip
b00cff6bfd1f1686f073a4fdf1cb937dbd58bf7510c659477805c03afdea0816  clang_format-22.1.8-py2.py3-none-manylinux_2_27_x86_64.manylinux_2_28_x86_64.whl
```

LLVM stays on 23.1.7 because 23.1.8 has no Windows x64 archive. clang-format
stays on version 22 because version 23 formats this code differently. The two
formatters only check style and never touch the programs.

Actions are pinned to a full commit, because a tag can be moved to other code:

| Action                    | Version | Commit                                     |
| ------------------------- | ------- | ------------------------------------------ |
| `actions/checkout`        | 7.0.1   | `3d3c42e5aac5ba805825da76410c181273ba90b1` |
| `actions/upload-artifact` | 7.0.2   | `cf430e030ddbb5b0abf93d22962f4752f3646cd9` |

Prettier and its plugins are pinned by `yarn.lock`, which holds a SHA-512 hash
for each package. Their install scripts are not run.

Submodules are pinned by commit in this repository. Only those are fetched, not
the submodules inside them.

## Runner image

Some parts come with GitHub's Windows machine and can't be pinned here: the
Microsoft C++ headers and libraries, the Windows SDK, Git, and the unpacking
tools. The workflow fixes the machine type to `windows-2025`, but GitHub updates
it about once a week. `BUILD-INFO.txt` records what each build used.

The build needs Visual Studio 2026 (version 18) or newer and stops if the
machine doesn't have it. If that happens, look up which label has it in the
[list of images](https://github.com/actions/runner-images#available-images) and
change `runs-on` in `.github/workflows/build.yml`.

## Update a tool

1. Download the new file from the source in the table and compare its SHA-256
   hash with the one published there.
2. Change the version and the hash together in the workflow, and update this
   page.
3. Run the build. A wrong hash stops it before the tool runs.

Dependabot can suggest newer versions of the actions. Nothing is merged
automatically, so read what changed first. It doesn't suggest submodule updates,
because that code goes into both programs and needs a review.
