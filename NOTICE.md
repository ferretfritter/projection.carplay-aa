# Attribution

- `native/converter.c` (`files/libCarPlayConverter.so`) is adapted from `leafiaaac.c` in
  [hmgapi-wireless-cp-aa](https://github.com/Open-HMG/hmgapi-wireless-cp-aa) (`wireless-carplay-aa/native/leafiaaac`),
  by VysseCodes and contributors, AGPL-3.0. Modified for NEMESIS from 2026-11-07 (restructured, LivePatch loading,
  codec concealment and input checks); this repository's history lists the changes.
- The manufacturer's applications, libraries and firmware are not part of this package.

## CarPlay Scale screen description

`native/livepatch/screen/` (built as `bin/livepatch-screen`) is adapted from `hooks.c` and `seg.S` by the cp-climate
contributors, GPL-3.0-or-later, modified for this package from 2026-12-19. The view area layout comes from LIVI
(https://github.com/f-io/LIVI) by Lasse Heitgres.
