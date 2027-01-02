# Windows Defender detection

**Verdict: probably a false positive.** Nothing in the flagged build pointed to
tampering or malicious code. This was a check of the files without running them,
so it is strong evidence, not proof.

Checked on 2027-01-02 (UTC).

## The detection

| Item      | Value                                                                                                         |
| --------- | ------------------------------------------------------------------------------------------------------------- |
| Name      | `Trojan:Win32/Wacatac.C!ml`, alert level Severe                                                               |
| File      | `boiii.exe` inside `boiii-Release.zip`, just downloaded                                                       |
| Build     | [Run 53219760546](https://github.com/GP-Development/boiii-free-audited/actions/runs/53219760546), for PR #17  |
| Commit    | `f08ba96`. `BUILD-INFO.txt` names `5bfe9075`, the temporary merge commit that GitHub makes for a pull request |
| Zip       | SHA-256 `98d61123d97c5c0cbc4434e37816b5e8c3ba9105b41f666cbc98dad7e29e5b34`                                    |
| boiii.exe | SHA-256 `48eaf81b136d28085401b142cd003ac2a73f5b8fbc60cd04a747fb7e186a91c4`                                    |

`!ml` is generally understood to mean that a machine learning model made the
decision, not a match with a known virus. The source for this is answers on
Microsoft's community forum, not its documentation.

## What was checked

The files were downloaded from GitHub to a separate Linux machine and never run.

| Question                                  | Answer                                                                                                    |
| ----------------------------------------- | --------------------------------------------------------------------------------------------------------- |
| Did the file come from our own build?     | Yes. The address in the alert is the one GitHub gives for this build's `boiii-Release`                    |
| Did it change after the build?            | No. The zip has the hash that GitHub recorded, and every file matches `SHA256SUMS.txt`                    |
| Is `data/` the same as in the repository? | Yes, identical                                                                                            |
| What changed since the build before it?   | Launcher and help text, and one warning box that was removed                                              |
| Is anything hidden in the exe?            | No packing, nothing after the end of the file, and no section that is both writable and executable        |
| What is embedded in it?                   | Files from `src/client/resources`, identical by hash, the icon, and `tlsdll.dll`, described below         |
| Was unknown source code compiled in?      | None found. All 461 files under `src/` that the debug symbols name exist here. The symbols match this exe |
| Does it contact unknown servers?          | None found. The Demonware names are answered inside the program, and `192.0.2.x` is reserved for examples |
| Does it start other programs?             | Only itself, to restart, and the crash dump folder in Explorer                                            |
| Does it start with Windows?               | No code for it was found. Its own registry write is the graphics card preference for its own exe          |

## Likely reasons

The program does things that malware also does. Which of them mattered is not
known, because Defender doesn't say.

- **It writes a DLL to the temp folder and loads it.** `tlsdll.dll` is built
  from `src/tlsdll` and reserves memory that the game needs for its threads. It
  has one function, which returns the address of that memory.
- **It loads `BlackOps3.exe` into its own process and patches it** while it
  runs.
- **It hides debuggers and tools such as Wireshark** from the game's copy
  protection, in `arxan.cpp`. The names of those tools are therefore in the exe.
- **It has no signature and no reputation.** Every build is a new file that
  Microsoft has not seen before.
- **Its version information was wrong.** It said the exe was a DLL with the
  internal name "something".

## What was changed

Only the version information, in `src/client/resource.rc`: both programs now say
that they are applications, and their internal names are `boiii` and
`boiii-client`. This is a correction. It may not stop the detection.

The DLL stays inside the exe. It is written to a new folder with a random name,
locked, and compared with the original before it is loaded, so another program
can't swap it.

## What this does not prove

- The program's behaviour while running was not observed. That is the
  [VM test](vm-test-checklist.md), which is still open.
- The code was searched for suspicious calls, not read line by line. The same
  goes for most libraries: see the [submodule review](submodule-review.md).
- The symbols show which source files went in. They don't prove that the
  compiler and Microsoft's libraries on GitHub's machine were clean.
- `core_ffotd_tu32_593.ff`, a game data file from upstream, is compressed or
  encrypted. Its contents were not seen.
- No other antivirus was tried.

## If it happens again

1. Leave the file in quarantine, and don't add an exclusion to get past it.
2. Compare the hash of `boiii.exe` in `SHA256SUMS.txt` with the one on the run
   page. See [Check the download](../building.md#check-the-download). If they
   differ, delete the file and don't run it.
3. Search for the hash on VirusTotal. A few vague or machine learning detections
   fit a false positive. Several that name the same malware don't.
4. Report it to Microsoft on the
   [file submission page](https://www.microsoft.com/en-us/wdsi/filesubmission),
   as a software developer, as incorrectly detected. An answer covers that file.
   The next build is a new file and can be flagged again.
