# Wireless CarPlay and Improved Android Auto

Wireless CarPlay and a steadier Android Auto.

A [NEMESIS](https://github.com/xwtk/hmg_nemesis) package (`id=projection.carplay-aa`) for the Gen5W head unit. Install it from the NEMESIS Package Store.

## External USB Wi-Fi

For cars without the factory Wi-Fi module, the package also accepts a hotspot from an external USB adapter. The
`Projection Network` switch in the Enhanced Phone Projection app selects `Auto`, `Built-in`, or `External adapter`.
`Auto` uses the built-in module when `wlan0` exists and otherwise the external adapter's `rtwlan0`.

`svc/extnet.sh` reads the external hotspot's SSID and PSK from the HKG package's `hotspot.conf` and calls EWF's
`NemAp extsync` (wireless.projection 2.0.7 or later). That copies them into the native `ConnectivitySSID` and
`ConnectivityPSK`, so iAP2 keeps using `WifiManager` and no extra iAP2 patch is needed. It also updates the
projection entry in `softap.conf` when the vendor store keeps two networks there. Entry 0 (the owner's hotspot)
is left alone.

With `External adapter` explicitly selected, a missing adapter or invalid hotspot/EWF configuration records
`external-unavailable adapter` or `external-unavailable config`; a local state-write or `NemAp extsync` failure
records `external-unavailable sync`. The service clears its temporary/cache files so a later check retries the
sync, and these failures avoid an automatic native restore. Adapter/config status says settings were left
unchanged; sync status says retrying because `extsync` may already have applied credentials before a later local
state write fails. An `external <interface> <ssid>` marker is active only while that interface exists; a missing
or unreadable marker means waiting for the initial sync. Recovery replaces the failure marker with the normal
external marker. This is not strict External-only credential enforcement: `Auto` remains the fallback-friendly
choice when the external hotspot may disappear.

## Wireless CarPlay connect log

Bluetooth and DiPO write one line per wireless CarPlay step (CarPlay link up or down, CarPlay link or Bluetooth
connect started, iAP2 offered, iAP2 up or down, waiting for AirPlay, AP cycled, session started or ended, CarPlay
offered again, Bluetooth started with the car on) to the events log buffer, which keeps a whole drive; the main buffer
turns over in about a minute on these units. Read it after a failed start:

```sh
adb logcat -b events -v time -d | grep 1313164544
```

## Custom Scaling

CarPlay is scaled in the answer to the iPhone's `/info` request (`native/livepatch/screen`, applied to
`libCarPlayCore.so` by `bin/lp-core` after the core patch). The main display's physical width and height are
multiplied by 100 / percent, and the display is described as one full-screen view area with the dock at the side.
A larger percent reports a smaller screen, so CarPlay draws larger. The setting is read for each answer, so a change
applies at the next CarPlay connection. At 100% `/info` is left as DiPO built it. If this patch does not fit a unit's
library, the core patch is installed alone and CarPlay is not scaled.

Android Auto uses the same stops. The wide offer is 1920×720 at 240 dpi. 100% leaves that density
alone, and a larger percent raises it. `HKMC_GPM` reads it when it offers a video size, for both transports.

Enhanced Phone Projection 4.1.1 shows one Custom Scaling row. Global stores `scale_mode=0` and
`scale_global`. Otherwise each phone keeps `aa_scale` and `carplay_scale`. The index is 0..6 for 70%..130%.

## Bluetooth Java sources

`native/bluetooth/src/` holds the Java of the Bluetooth classes the package adds as a whole (`NemBoot`);
`native/bluetooth/stubs/` has compile-only signatures of the stock and smali classes they call.
`native/bluetooth/build.sh` compiles them (javac, d8 `--min-api 17`) and writes their smali, which goes into the
patched Bluetooth tree the pack is made from.

## Tests

`bash native/tests/extnet_test.sh` (host only, needs `mksh`: `svc/extnet.sh` against a fake external hotspot and `app_process`, and the switch scripts; CI runs it through `.github/package-test.sh`).
`bash native/tests/scale_test.sh` checks the CarPlay width steps against the stock 0.67, including the packed smali.
`bash native/tests/aa_test.sh` checks the Android Auto density steps against 240 dpi, including the packed smali.

## Building

- Package zip: `python3 tools/make_nemesis_package.py <this folder> -o projection.carplay-aa.zip` from the NEMESIS repository.
- LivePatch packs (`files/porter/`) are made with the NEMESIS porter (`porter/`, `tools/porter.sh`). The stock head-unit
  apps they are made from belong to the manufacturer and are not published (`native/porter/` stays out of git).
- Not in git: `files/libCarPlayConverter.so`, built from `native/converter.c` by `.github/package-build.sh` (NDK r27d, API 21, then `native/livepatch/strip_gnu_dynamic.py`; CI and releases run it). Add it before packaging by hand.

## History

Moved out of [hmg_nemesis](https://github.com/xwtk/hmg_nemesis) (`NEMESIS Source/packages/projection.carplay-aa`) at commit `41ae0bc`, with its history. Older history
(before the `Sources/` to `NEMESIS Source/` move on 2026-11-15) is in that repository.

## License

AGPL-3.0: see `LICENSE` and `NOTICE.md`.
