# AmigaWork GitHub synchronization manifest

Destination: private repository `KarlSheldon/AmigaWork`, branch `main`.

Each ZIP below contains the current project source, native binaries/libraries where present, tests, installers, descriptors, documentation, licences, and checksums. Transient `build/` directories are excluded. Every archive was integrity-tested and compared byte-for-byte with its current local project files.

## Archives

| Archive | Bytes | SHA-256 |
| --- | ---: | --- |
| `releases/AmigaWebIRC-AmigaOS31-68040.zip` | 6582497 | `0ee0fe3393dd526821ddd1468e0e8784310dd61860276c0398643f0229b8198b` |
| `releases/Lua-5.5.1-AmigaOS31-68040.zip` | 848906 | `bd7c780b31ffb6fa641d92d99b35a3ff9f56a5de5315d8c3208aa9abd02cdef2` |
| `releases/AmigaVK-0.1-AmigaOS31-68060.zip` | 1263279 | `56c3bc57264a62f7f631bdd4f684581b4bbd548b365c4f80f4d397bd1a839e50` |
| `releases/AmigaDrive-0.1-AmigaOS31-68040.zip` | 99074 | `dc20be0c6378d48bf573345ae6d861443275fd7e2e4acd03c2915dcf1e76baf8` |
| `releases/AmigaJSON-0.1-AmigaOS31-68040.zip` | 2035666 | `e73427fd974b68b9a7fb32b8eb9732da175cc00520d10726e62305583ee98807` |
| `releases/AmigaMarkdown-0.1-AmigaOS31-68040.zip` | 129764 | `cb524ad39e814a616d9a412d65415c5eb488b6fa2b02244555e4b61bce8777bb` |
| `releases/AmigaPDF-0.1-AmigaOS31-68040.zip` | 484431 | `0fd5f4ae1b421024584ee9bfe99e26d9cec021cd6c2a632d8a2fcf225aa4e7cd` |
| `releases/AmigaSDL3-0.1-AmigaOS31-68040.zip` | 113732 | `5923075ead43432ac13481502357f079067be5e19c02a7122d5732a0b06ffdac` |
| `releases/AmigaWebTypes-0.1-AmigaOS31-68040.zip` | 13014015 | `b42d4a2dd07b4c999f4c949a3273bca29adb97adeeddf113ce785cd5f01ebd64` |
| `releases/AmigaX-0.1-AmigaOS31-68040.zip` | 119841 | `20bb8420c7caef129e15ad4fa5125eec2fcce7d69e659720c1db95ab2e3bcd77` |

## Source directory mapping

- `AmigaWebIRC-AmigaOS31-68040.zip` corresponds to the existing `AmigaWebIRC/` source directory.
- `Lua-5.5.1-AmigaOS31-68040.zip` corresponds to the existing `Lua-5.5.1/` source directory.
- `AmigaVK-0.1-AmigaOS31-68060.zip` corresponds to the existing `AmigaVK/` source directory.
- The other archives retain their versioned project directory names.

## Preservation rules

- Keep all existing remote-only projects, including AmiJS, AmiTelnet, AmiWork, GCC-Native, and Python-3.11.18.
- Do not modify or remove the separately maintained `AmigaFTP60/` content during this synchronization.
- Do not delete remote files merely because no corresponding local file exists.
- Verify uploaded ZIP SHA-256 values before describing binary synchronization as complete.

## AmigaWebTypes verification limit

AmigaWebTypes host, sanitizer, clean-archive, and native 68040 Vamos engine tests pass. Custom datatype instantiation and physical AGA/RTG display remain unverified because Vamos returned `NewDTObject failed, IoErr=0` for the custom classes.
