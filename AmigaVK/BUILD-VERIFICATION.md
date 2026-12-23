# Build and verification record

Verified on 2026-12-23 UTC.

## Toolchain and static checks

- Compiler: Bebbo `m68k-amigaos-gcc` 6.5.0b (`20261216163111`).
- Target flags: `-m68060 -m68881 -O2 -std=c99 -fno-strict-aliasing`.
- Link mode: native Amiga runtime with `-noixemul`; AmigaVK and libm statically linked into the demo.
- `AmigaVKDemo` is recognised as an `AmigaOS loadseg()ble executable/binary`.
- The executable contains the `$STACK:262144` cookie.
- Native hardware-FPU instructions are present in the rasterizer, including `fcmps`, `ftsts`, `fmulx`, `faddx`, `fmovex`, and `fmoves`.
- `libAmigaVK.a` exports the expected m68k symbols (shown with the toolchain's leading underscore), including `_vkCreateInstance`, `_vkQueueSubmit`, `_vkCreateAmigaSurfaceAMIGAVK`, and `_vkCreateAmigaPipelineAMIGAVK`.
- Disassembly of the Amiga backend confirms CyberGraphX calls at `BestCModeIDTagList` LVO -60, `GetCyberIDAttr` LVO -102, and `WritePixelArray` LVO -126 (`-0x7e`).
- No ixemul runtime string or dependency is present in the demo.

Final file identities after the clean build:

```text
7286dd4ec753b7cbba11120f816fac8b3510e53135c03039b37a9ab7b052849e  AmigaVKDemo
ab1b7c3118cfa9cc33eb4e94592e3934676de75128f907e08e5abf8b66a238cc  libAmigaVK.a
```

`SHA256SUMS` covers all packaged files, including these final binaries.

## Host regression test

`make host-test` compiled the same core and rasterizer against the headless backend and passed:

```text
PASS: 1152 interpolated pixels; clear, scissor and error paths verified
```

The test checks instance/device/queue creation, vertex-buffer allocation and mapping, command recording/submission, a 64×64 interpolated triangle, clear colour, scissor exclusion, and rejection of unsupported instancing. A separate headless demo run produced a readable 64×64 PPM image.

## Native m68k execution

The final Amiga executable was run with Vamos using its 68040 emulation mode:

```sh
vamos -C 68040 -m 8192 -H disable ./AmigaVKDemo -- --aga --frames 2 --dump native.ppm
```

It completed two native AGA-selected frames and wrote a valid 320×256 PPM. The resulting image was checked for distinct background/centre colours and is included as `AmigaVKDemo.png` after 2× nearest-neighbour enlargement.

During that run, Vamos logged calls to `LoadRGB32`, both `WriteChunkyPixels` presentations with the expected 319×255 inclusive end coordinates and 320-byte row pitch, and `WaitTOF`. Vamos also warned that several Intuition window tags and the graphics calls use its default implementations. Therefore this test verifies native code execution and API invocation, **not** visual correctness of physical AGA bitplanes on real hardware.

The `--help` path also completed under Vamos. Although Vamos used 68040 emulation, the delivered build target remains 68060+FPU; this does not constitute real-68060 hardware validation.

## RTG boundary

An explicit RTG run under Vamos exited cleanly with:

```text
AmigaVK: vkCreateAmigaSurfaceAMIGAVK failed (-3): RTG requires cybergraphics.library v40 or newer
```

No CyberGraphX RTG display was available. Mode selection, ARGB presentation, and real visual output have therefore **not** been runtime-tested. The implementation uses the documented phase5 CyberGraphX ABI, and its call sites were statically inspected, but a real CyberGraphX system or RTG-capable emulator test is still required.

## Remaining test requirements

- Real 68060+FPU hardware.
- Physical AGA display/palette verification.
- CyberGraphX RTG display at both 32-bit and 16-bit modes.
- ESC/close-event interaction on real Intuition.
- Vulkan API conformance is not claimed and has not been tested; this is a deliberately minimal subset.
