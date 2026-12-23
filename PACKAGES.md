# AmigaWork package identities

## Complete source/executable ZIP archives

| Package | SHA-256 |
| --- | --- |
| `AmigaWebIRC-AmigaOS31-68040.zip` | `7efd937c5dded86753f301aebe7a2a0294155cd760cf0fdbf15d714d5047fb70` |
| `Lua-5.5.1-AmigaOS31-68040.zip` | `76c33cf64dac84f1cee506123a13e9a4ead94cef941ce7b74dd366b0f575097e` |
| `Python-3.11.18-AmigaOS31-68040.zip` | `7c3b73ebdfbbca1f059eef00ca83f8273bd0036452431cdc8812c33161429e0a` |
| `AmigaVK-0.1-AmigaOS31-68060.zip` | `efaefaf4c3b625fc32d60c57e0757e8e3a6d1fbbbe569b755993d8556d8f278b` |

## Native executable identities

| Executable | SHA-256 |
| --- | --- |
| `AmigaWebIRC` | `ec234c418ca46d5f12ae49a1526889fd4dfb21f2183042dde35426b309c0711b` |
| `lua` | `d042c990cd3fcc1a1a6374924bd316a71673286d5818f6eed7bd66a3885d7f27` |
| `luac` | `124ddaebcdecf4a7e329e7e2d5795446e5f82d0ed9b81f2e3b737bc223e95ea6` |
| Python 3.11.18 `python` | `6443da658f63f613d9da0a846676c9425000bcf0b1761793b435542a2d808a0b` |
| `AmigaVKDemo` | `7286dd4ec753b7cbba11120f816fac8b3510e53135c03039b37a9ab7b052849e` |

## Source verification

The AmigaVK and AmigaWebIRC repository source files match their packaged counterparts byte-for-byte, confirmed with Git blob hashes. AmigaVK passes its headless regression test and a clean 68060+FPU cross-build. AmigaWebIRC cross-compiles against AmiSSL to the executable hash listed above.

These hashes identify build artifacts; they are not claims that every binary is hosted in this text-source repository. The GitHub file interface used for this upload accepts text source files but not binary executables or release assets.
