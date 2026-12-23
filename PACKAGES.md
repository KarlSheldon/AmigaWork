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

## AmiNet package identities

| Artifact | SHA-256 |
| --- | --- |
| `AmiTelnet-source.zip` | `3331934a180fe7f7755a034aa405c2a036cd00599c81cd4d0ea6c6150b393e96` |
| `AmiTelnet.exe` | `8b5da802aa2ac45d39a6dbd749cd54cb8a73ec65117e05e794cb0f3b7e45a3be` |
| `AmiJS-source.zip` | `4c897af808fe4aae35c9837b72d4542f54878a5ec11f85302bb4b2abb20cffbb` |
| `AmiJS.exe` | `66927d8eeb5dccdce434d7d351b326b28ff64c0ec045e51bfb63f5c0ba40fd15` |
| `AmiJS.soft.exe` | `3ec06c48eb1766473f045979b1300152b06cb9ec3d1187b025852b6eebe77fc0` |
| `AmiJS.fpu.exe` | `6fafd3d073db012136a210937cfc341f421f38f7c2d86ee504835488932456fb` |
| `GCC-Native-source.zip` | `285258f0869ab655167193e77baae8d4aef074aa89a3b7343b55faf26d286d93` |
| `m68k-amigaos-gcc-16.2-rc28-m68k-amigaos.lha` | `dd5394c6a32bd4da931571a5530e237cb843c60b1749bf090b5e524fa126d719` |

The AmiTelnet and AmiJS repository sources match their packaged `source`
directories byte-for-byte. GCC-Native contains the release-tagged build-system
source, module manifest, documentation, and tests; its complete module source
snapshot is in the separately distributed `GCC-Native-source.zip`.

## Source verification

The AmigaVK and AmigaWebIRC repository source files match their packaged counterparts byte-for-byte, confirmed with Git blob hashes. AmigaVK passes its headless regression test and a clean 68060+FPU cross-build. AmigaWebIRC cross-compiles against AmiSSL to the executable hash listed above.

These hashes identify build artifacts; they are not claims that every binary is hosted in this text-source repository. The GitHub file interface used for this upload accepts text source files but not binary executables or release assets.
