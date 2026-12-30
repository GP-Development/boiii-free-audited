# Launcher fonts

Saira by Omnibus-Type, under the [SIL Open Font License 1.1](OFL.txt). The files
are unchanged copies from
[Omnibus-Type/Saira](https://github.com/Omnibus-Type/Saira), commit
`c9d45ed2d56abb57e97c615cb89d0b9c9319e848`, folder `Saira/fonts/ttf`.

| File                        | Used for             |
| --------------------------- | -------------------- |
| `SairaCondensed-Medium.ttf` | Text                 |
| `SairaCondensed-Bold.ttf`   | Headings and names   |
| `SairaExpanded-Bold.ttf`    | The title at the top |

## Security

ImGui's font reader isn't made for files from strangers: a harmful font could
run code. So the fonts are built into the programs and never loaded from a map,
a mod or the game's folder. `tests/launcher_fonts_test.sh` stops a changed or
added font whose SHA-256 hash isn't here:

```
647c3a2f6183d1d4908c0edf8fff4f5e0c4a1854f2303f4d93f1cc3dd2a1c0d3  SairaCondensed-Bold.ttf
9aced533b166bdeb432764f9231a58bcaf4b4db14ba4c525d0af8f8663c08c75  SairaCondensed-Medium.ttf
c4af3fc6eebfaaf4b8066b703ceaa79fbc36d6c95b28b9a63691a0a72afcc741  SairaExpanded-Bold.ttf
```

To update one, take it from the repository above, look at what changed, and
change the commit and the hash together.
