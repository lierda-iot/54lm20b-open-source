# Opus 1.4 dependency

`opus-1.4/` is a byte-for-byte copy of the Opus source in the reference CAT1
project's `components/thirdparty/opus/opus-1.4/`. The reference project is
`D:\WorkSpace\Lierda\SVN\branch\CAT1\cat.1_prj\cat1.bis_opencpu_internal`.
Upstream: https://opus-codec.org/ and https://github.com/xiph/opus .
License and notices are retained in `opus-1.4/COPYING` and source headers.
The reference already contains include-path adaptations; this import does not
edit any of its vendor files. `SHA256SUMS` records the imported bytes:

```sh
cd component/thirdparty/opus
sha256sum -c SHA256SUMS
```

The external `CMakeLists.txt` and `sources.cmake` select the portable fixed-point
source lists from the vendor `*_sources.mk` files. No NEON, ARMv7 assembly,
runtime architecture dispatch or floating-point API is enabled. Only e_badge
links this dependency; no existing example or libmad source is modified.

The e_badge adapter uses `opus_*_get_size()` / `opus_*_init()` with exclusive
application workspace memory. Upstream `NONTHREADSAFE_PSEUDOSTACK` globals are
bound to its guarded 120000-byte temporary region before initialization. All
Opus calls must be serialized, including encoder and decoder calls; this target
is not a general concurrently callable codec service. Never call the allocating
`opus_*_create()` APIs from this application.

On Zephyr, only Opus uses `-O2`; `.su` / `.ci` files provide stack usage and call
graph information. Pseudo-stack allocation does not eliminate ordinary C locals:
the fixed-point SILK encoder needs a dedicated, sufficiently sized thread stack.
The adapter remains outside the vendor directory at
`examples/L-BT05M2A0-N-BADGE/demo/e_badge/src/recorder/audio_recorder_opus.*`.
