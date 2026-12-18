# Notes for AI assistants working on this repo

Fork: MiguelMoraleja/Drumboy-Pro. Firmware: `02 Software/Drumboy-Pro-App-H723`. Planned work: `BACKLOG.md`.
Preparing samples or drumkits: `docs/drumkit-specs.md` (formats, limits, names, kit file layout) and the checker `02 Software/tools/check_drumkit.py`.

## Before pushing firmware changes

- `make -C "02 Software/Drumboy-Pro-App-H723" WERROR=1` (our code builds with zero warnings)
- `make -C "02 Software/tests"` (host tests: fills, routing, beat list, Euclid)
- Put hardware-free logic in `Core/Library/Global/*.h` with a host test.
- Test builds for the owner's device: `make package`; the file must reach the SD card at its exact size (the bootloader shows SIZE-CHECK otherwise).

## Sound quality comes first

The owner's standing rule (2026-11-13): never trade sound quality for speed, memory or simplicity. If the audio engine runs out of processor time, find the room elsewhere (data cache, faster code, the unused DTCM RAM, a leaner screen, a specialized firmware build for heavy use) and do not thin out filters, effects, bit depth or sample rate. A cheaper algorithm is only acceptable if it sounds the same. Say so in the backlog when a choice touches this.

Songs and kits are saved only through `slotSave` (`Global/SlotFile.h`: temp file, checked, replace; backlog 65), never in place; a coefficient set the audio interrupt reads together is published inside an `IrqGuard` scope (`Global.h`); timer interrupts (`interruptPlay` and the others) never draw on the LCD: set a flag, draw in `update()`.

New full-area screens: the numbers go in a hardware-free header (`GeneratorView.h`) and the drawing in a header-only template over the LCD (`GeneratorScreens.h`) with a host test on a pixel buffer using the firmware's font tables (`test_generatorscreens`: inside the lane area, only characters the font has, no overlaps; run it with `GS_DUMP_DIR=dir` to write PPM pictures and look at them). `RAM_D1` has about 34 KB free (V1.26, after the LFO sine, the sample-read kernel tables and the stems' copies) and the DTCM only about 6 KB (backlog 67, 78); the 32 KB `RAM_D2` (`.RAM_D2`, not zeroed) holds the SD TEST's piece buffer (backlog 79), which other main-loop work that never runs during the test may share: put new buffers that no DMA touches in the DTCM (`.dtcm`, zeroed in `main` after the static constructors, so an object with a constructor is built in `Controller::dtcmInit()`), check the free space in the `make` output (`arm-none-eabi-size`, `objdump -h`), and keep big arrays off the 16 KB stack.

SD writes with the data cache on need a cache clean before every DMA (`FATFS/Target/sd_diskio.c`): a missing clean in the scratch-buffer path corrupted two cards (backlog 56). Any new DMA from a cacheable buffer needs the same.

The SD driver must never wait long: the HAL's error callbacks are connected in `FATFS/Target`, a transfer is bounded to 0.8 s, and the vendored HAL has shorter command timeouts (`SDMMC_CMDTIMEOUT` and `SDMMC_STOPTRANSFERTIMEOUT` 200 ms in `stm32h7xx_ll_sdmmc.h`; re-apply after a CubeMX regeneration; backlog 62). Anything that can take longer than a second in the main loop must feed the watchdog (`IWDG1->KR = 0xAAAA`). The build uses `-Ofast -ffast-math`: a float compare does not catch NaN or infinity, use `finiteOrZero` (`DspMath.h`). newlib-nano has no float printf: `%f` prints nothing on the unit (the channel strip's and CHAIN's numbers were blank until V1.25), so numbers go through `fixedText` (`FixedText.h`); `test_fixedtext` fails on a float conversion in the firmware sources.

The flash is nearly full (V1.26 with the STEMS page and the reverb rework: about 11 KB left of 896 KB). A `const` table in a header is copied into every .cpp that reads it: don't read `kEncoderFuncDataLibrary` (4.8 KB) from a new file. Code off the audio path may be compiled for size (`CTRL_COLD` in `Controller.cpp`, also on the largest view drawings, `STEMSMALL`, `FVSMALL`, `#pragma GCC optimize("Os")` around the cold part of `ControllerStems.cpp`); never the audio path. The stems (V1.26, `ControllerStems.cpp`, backlog 79) write the card from the 1 ms SysTick (`stemPump`) by raw DMA (`SD_RawWriteStart` / `SD_RawWritePoll`): every FatFs call of the main loop first lets that write end (`SdMainBusy` in `sd_diskio.c`), so new code that drives the SDMMC outside FatFs must hold the card with `SD_MainHold`. Their rings sit at the top of the sample pool while a take runs (`stemRingOffset`, `stemRingTotal`). A long FatFs call on a big file (seconds of FAT walk on FAT32) feeds the watchdog per sector with `SdLongCall` set (`StemLongCall`).

The Makefile does not see a change of `DCACHE` or `PROFILE` (the data cache is on by default since V1.15; `DCACHE=0` turns it off): use a clean or another `BUILD` directory after changing them, and build the update package with a clean `build/`. Update file names stay within 28 characters (the bootloader ignored a 31-character name).

The sequencer (`interruptPlay`, V1.25 GROOVE): when a hit plays is `layer_dueOf` (its stored position under SWING, then its NUDGE); it plays once `grooveDueNow` (due, at most 32 ticks late), and the loop runs from `grooveLoop.start` to `grooveLoop.end` (LOOP START / END), not from 0 to `songInterval`. A layer's play pointer moves with `beatListStepPlay` (after its last beat `playPassDone` until the wrap) and is searched again with `layerSong_calculatePlayBeatNum`; a recorded hit goes through `layer_recordBeat`.

## Crash reports

A crash restarts the firmware and shows `CRASH k AT pppppppp` (also a line in `System/Crash.log` on the SD card; `CrashRecord.h`). To find the code: check out the commit of that firmware, `make`, then `arm-none-eabi-addr2line -f -C -e build/app.elf 0xpppppppp` (also the `lr` value from the log). Builds are reproducible, so the addresses match the released file. kind: 1 HardFault, 2 MemManage, 3 BusFault, 4 UsageFault, 5 NMI, 6 Error_Handler. Kind 7 is the watchdog (a stall): `CRASH 7 Snn Ppp #aaaaa` (until V1.24 a blank, the font has no `@`) = stage, page (hex) and the low 20 bits of the flash address the main loop was stuck at (seen by the SysTick stall detector after 4 s; the full pc is `psr=` in `System/Crash.log`, its caller `bfar=`): run addr2line on it as above. An I2C event interrupt with no transfer running (`XferISR` NULL) fired for ever until the build of 2026-12-17 (`I2B1BE`, backlog 81): `i2cStrayEvent` in `stm32h7xx_it.c` turns the enables off, `HAL_I2C_ErrorCallback` stops a DMA the HAL left armed after a bus error; keep both after a CubeMX regeneration. Since V1.25 a stall inside `HAL_Delay` records the function that called it as the pc (`stm32h7xx_it.c` replaces the HAL's weak `HAL_Delay`). Addresses of `CRASH 7` before the build of 2026-12-16 are start-up's own `HAL_Delay(100)`, not the stall's (the detector ran during start-up; backlog, crash report of 2026-12-16). Since then the watch starts after start-up and the audio interrupt samples too: `I` instead of `#` = stuck in an interrupt or one firing without end (`cfsr` = 16 + IRQ, bits 16-23 the sampler: 1 SysTick, 2 audio, bits 24-31 the share of looks that found an interrupt, percent), `hfsr` = the audio load during the stall (tenths of a percent; `LOV` from 99 %), no address = interrupts off or a top-priority interrupt.

## Every release

1. Bump `Version.h`, merge to `main`; the owner creates the release `vX.YY` (lowercase v) on github.com.
2. Check the Release workflow attached `Drumboy_Pro_Fw_XX_YY.bin` and that it matches the hardware-tested file.
3. Update the app `docs/app/drumboy-pro-inside.html`: new row at the top of `RELEASES`, version in the header, and every tab the release changes (new features get explained there). Republish it to https://claude.ai/artifact/VvFjAK4W1L5SNTW9hCqYEj (pass that URL so the link stays the same).
4. Update `BACKLOG.md` status and the README feature list.
