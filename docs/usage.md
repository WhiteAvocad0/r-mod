# Detailed Usage, Card Preparation, and Safety Notes

> [!CAUTION]
> **Source / Developer Preview for the Original EOS R5. Tested on Firmware `2.2.1` Only**
> This repository is **not** a turnkey installer, **not** a full Magic Lantern port, and includes **no** automatic camera-side `EnableBootDisk` runner and **no** card formatter. The command-line builder never writes cards. Only R Mod Assistant offers opt-in card steps: guided Canon Basic card preparation for user-run BootDisk enable/disable on a `<= 32 GB` FAT32 SDHC card ([gui.md](gui.md#step-2-enable-bootdisk-one-time)), and boot-marker preparation ([Card preparation](#5-card-preparation)). Read every requirement and disclaimer below before putting a built image on an SD card.

| Chapter | What you find there |
| --- | --- |
| [1. Prerequisites](#1-prerequisites) | Camera, firmware, BootDisk, ROM dump, tools on the computer and card |
| [2. Firmware Guard & Provenance](#2-firmware-guard--provenance) | What the build and the camera check before anything of Canon's is changed |
| [Firmware versions](#firmware-versions) | Which versions an image works on, and what happens on another one |
| [3. Convert Your Audio Clips](#3-convert-your-audio-clips) | Sound files in the format that the build takes |
| [4. Build Offline](#4-build-offline) | The commands for every feature |
| [5. Card Preparation](#5-card-preparation) | How the image gets onto the card |
| [6. Camera Test Procedure & Runtime Behavior](#6-camera-test-procedure--runtime-behavior) | First start, and what each feature does in the camera |
| [Audio Profile (`shutter-feedback`)](#audio-profile-shutter-feedback) | Sounds at the start and with each photo |
| [Silent XPan Profile (`--profile xpan-crop`)](#silent-xpan-profile---profile-xpan-crop) | The wide XPan crop, without sounds |
| [Extras without XPan (`--profile extras`)](#extras-without-xpan---profile-extras) | The other features, without the crop |
| [Movie record indicator (`--record-indicator`)](#movie-record-indicator---record-indicator) | A tone when a recording starts or stops |
| [One-press screenshot (`--screenshot`)](#one-press-screenshot---screenshot) | Saves the camera's screen |
| [Crop ratio set in the camera (`--crop-ratio`)](#crop-ratio-set-in-the-camera---crop-ratio) | Other ratios than XPan, chosen in the camera |
| [Shutter count in the menu (`--shutter-count`)](#shutter-count-in-the-menu---shutter-count) | How often the shutter has moved |
| [Framing lines over the live picture (`--marker-lines`, `--marker-frame`)](#framing-lines-over-the-live-picture---marker-lines---marker-frame) | Center, thirds and the edges of another ratio |
| [False color (`--false-color`)](#false-color---false-color) | Six colors that show how a movie is exposed |
| [Key to the colors (`--false-color-key`)](#key-to-the-colors---false-color-key) | What each of these colors means, over the live picture |
| [Waveform, RGB parade and vectorscope (`--scopes`)](#waveform-rgb-parade-and-vectorscope---scopes) | Diagrams of brightness and color, made by Canon's hardware |
| [Page for the video tools (`--video-menu`)](#page-for-the-video-tools---video-menu) | All settings of the video tools, in Canon's menu |
| [Quick row (`--quick-row`)](#quick-row---quick-row) | The most used settings over the live picture, by finger or key |
| [Histogram as a diagram (`--histogram`)](#histogram-as-a-diagram---histogram) | How many points are dark or bright, larger than Canon shows it |
| [CIE diagram (`--cie-diagram`)](#cie-diagram---cie-diagram) | Which colors the picture has, measured once |
| [Diagrams in playback (`--playback-scopes`)](#diagrams-in-playback---playback-scopes) | The same diagrams over a photo or a clip that stands |
| [Diagrams in 8K MP4 and fast 4K (`--scopes-fast-modes`)](#diagrams-in-8k-mp4-and-fast-4k---scopes-fast-modes) | The same diagrams in the movie modes that have none without it |
| [7. Disclaimer, Known Limits, and Recovery](#7-disclaimer-known-limits-and-recovery) | What is not proven, and the way back to a plain Canon camera |

---

## 1. Prerequisites

1. **Camera & Firmware**:
   - An **original Canon EOS R5** (find its firmware in the camera's Setup Menu -> Firmware Ver.). R Mod is tested on **firmware `2.2.1`**. `shutter-feedback` and `extras` can also be built for [other versions](#firmware-versions) that no camera has started yet; `xpan-crop` is for `2.2.1` only.
   - All other models (R5 C, R5 Mark II, R6, R6 Mark II, R6 Mark III) have **porting / testing pending** and require their own verified implementation. **Never** downgrade firmware or cross-flash an R5 `2.2.1` binary onto another body.
2. **Persistent `BootDisk` Flag Already Enabled**:
   - Your camera must already have its nonvolatile `BootDisk` flag enabled through a separate, model-reviewed workflow (for example, Canon Basic `EnableBootDisk()` verified by ROM readback).
   - **Card markers and copying `autoexec.bin` do NOT enable the camera's internal `BootDisk` flag.**
   - Activation is a persistent camera-side change. This preview does not provide a general activation or uninstaller workflow; preserve the evidence and backups required by the model-reviewed workflow you use.
3. **Your Own `64 MiB` ROM Dump (`0xE0000000..0xE4000000`), or a build without one**:
   - The command line can build every profile without a dump: leave `--rom` out ([Firmware Guard & Provenance](#2-firmware-guard--provenance)). An `xpan-crop` image built that way ran on one R5 on 28 December 2026. The released R Mod Assistant 0.2.0 still asks for a dump; later versions don't.
   - For a build with a dump, obtain your own `67,108,864`-byte (`64 MiB`) main ROM dump (commonly `gang100.bin` via a trusted read-only Canon Basic `SaveAllRomImageToFile()` workflow on a FAT32 SDHC card).
   - **Never** upload, commit, or share Canon ROM dumps or firmware `.FIR` files.
4. **Host Tools**:
   - **Python `>= 3.11`** (no external Python packages; no automatic installs).
   - **GNU Arm Embedded GCC `15.2.1`** (reference toolchain directory containing `arm-none-eabi-gcc`, `arm-none-eabi-ld`, `arm-none-eabi-nm`, `arm-none-eabi-objcopy`, `arm-none-eabi-objdump`, `arm-none-eabi-readelf`, e.g., xPack GNU Arm Embedded GCC `15.2.1-1.1`).
   - **Existing `ffmpeg`** (only if converting source audio clips to the required WAV format).
5. **Known-Working Card Baseline**:
   - The private baseline has user-reported success on **`16 GB` FAT32 SDHC** and **full-capacity `128 GB` exFAT SDXC**. See [SDXC preparation and test evidence](sdxc.md) for the exFAT route and remaining limits.

---

## 2. Firmware Guard & Provenance

`tools/build.py` enforces strict immutable target-code checks on your `--rom` input:

- Verifies exact `64 MiB` (`67,108,864`-byte) dump length.
- Verifies the `256 KiB` (`65,536` `u32` words) additive checksum at `0xE0100000` equals `0x22C94093` and checks exact startup instruction bytes before patching.
- For `--profile xpan-crop`, additionally verifies all `156` XPan 4 KiB code/table pages, `3` single functions that the shared hooks call, `3` boot MMU table slices, `40` hook windows (`41` and `3` more fingerprinted pages with `--record-indicator` and/or `--record-stop-indicator`), the `3,360`-byte framing table (`0xE20CFC64`), and the `968`-byte stock menu vector resource (`0xE38F614C`) before deriving any build-time headers or vectors into `--output`.
- Allows per-camera settings variance outside immutable target code while **recording your actual full ROM SHA-256** as per-camera provenance inside `build.json` / `source-manifest.json`.
- The image checks the same checksum again in the camera. On firmware outside the image, for example after a Canon update, nothing of R Mod runs and the image attempts a normal start of Canon's firmware, as a plain Canon camera (seen on a camera with 2.2.1 and an image that expects a wrong checksum on purpose, not on a camera that really has another firmware). Before that the boot loader copies the programs of the CamIF processors into memory again, because it erased two of them when it read `autoexec.bin`. An image for [several firmware versions](#firmware-versions) also says on the screen why R Mod did not start. If the image does not recognise the parts of the boot loader that it needs for this, it does not start Canon's firmware and stops as before, with a dark screen. A copy that never ends can leave the screen dark too. In both cases take the battery and the card out. A damaged `autoexec.bin` stops the start as before; in an image for [several versions](#firmware-versions) only when its first part is damaged, else Canon's firmware starts.
- **Every profile can be built without `--rom`.** The checks are not skipped: the camera makes them itself at every start. The image then holds a checksum of each region that the builder would compare in your dump ([`config/region_checksums.json`](../config/region_checksums.json)) and no copy of anything from Canon's ROM. Canon's 4 KiB startup block is copied from the camera's own ROM in memory. If anything differs, nothing of R Mod runs and the image attempts a normal start of Canon's firmware, as on another firmware. The log then has zeros in place of the ROM SHA-256, and `build.json` has `"rom": null` and no ROM SHA-256. Seen on a camera with `2.2.1`: one `extras` image with the shutter count, built without `--rom` by an earlier version, started, and the Firmware page showed the count. One `xpan-crop` image built without a dump ran on the same firmware on 28 December 2026 ([what was checked](how-it-works.md#xpan-crop-built-without-a-rom-dump)). No camera has run `shutter-feedback` without `--rom` or an image that finds a difference in a region. After changing a region, write the checksums again with `python3 tools/no_dump.py --rom YOUR_DUMP`; that file says for each region what it is and why it is compared.
  - **`xpan-crop` without `--rom`:** the camera compares everything that the builder verifies in a dump for your options: the code pages (the three instructions that playback relies on lie in one of them), the `3` boot table slices, the framing table and the menu symbol. The XPan crop also uses two pieces of Canon's data. The image has empty places for them, and the camera copies them from its own ROM after all regions were equal: of the 12 framing rows everything but the three numbers that R Mod changes, and the 168 bytes of structure around the menu symbol's outline. R Mod's own outline, its three length fields and its three numbers for each row are in the image. The builder compiles the sources that hold the rows a second time with other values in the empty places, and stops if any object differs in more than the table.
  - **What was checked on a PC, not on a camera:** an emulator started images of twelve option choices with a real `2.2.1` ROM. After the camera's copy, R Mod's part in memory was the same as that of the build with `--rom`, byte for byte, apart from the source id and the ROM SHA-256 text. With one bit changed in any compared region, Canon's firmware was started and nothing of R Mod was installed. With a bit changed in one of the two boot loader functions that the way back to Canon uses, the image stopped instead, also with nothing installed.
  - **What the comparison costs:** it runs once at each start and reads 0.27 MB of Canon's ROM for `shutter-feedback`, 1.05 MB for `extras` with all options, 0.87 MB for `xpan-crop` and 1.10 MB for `xpan-crop` with all options. That needs about 7, 28, 23 and 29 ms. This is an estimate, R Mod itself has not been measured: another program needed 6.6 to 6.9 ms on an EOS R5 with `2.2.1` for a sum and a CRC-32 over 256 KiB, which is more work for each byte.
  - **Why it is not skipped at later starts:** it protects the one start after a firmware update, or in another camera. A note "already checked" would have to be stored on the card and be checked itself.
- **There is no `--force` or skip-check flag.** Never bypass a ROM mismatch, never edit target checks to force another firmware version, and never copy another camera model's binary.

### Firmware versions

A build of `shutter-feedback` or `extras` without `--rom` works on each firmware version of the EOS R5 that has a file in [`config/firmware/r5`](../config/firmware/r5) and on which your options work; `2.2.1` is the one they were written and tested on. You need not know or choose which one your camera has: the camera finds out at each start, by the checksums of Canon's program and of the boot loader, never by a version number.

> [!WARNING]
> **Only `2.2.1` has ever run on a camera.** For the other versions the addresses were compared with Canon's code on a computer, and the camera compares that code again at every start. Nobody has started R Mod on them yet. The build prints which versions are in the image and which of them nobody has tried.

- **`--firmware VERSION`** makes an image for that version (and `2.2.1`) only. `--firmware 2.2.1` makes the image without any table. This image is not byte for byte the one that R Mod built before there was a choice, and can be a few bytes larger: the start code, which every image has, now also knows the boot loader of the EOS R6 on the way back to Canon's firmware. With `--rom` it is always `2.2.1`.
- **An older version may come with a boot loader that R Mod does not know.** The boot loader is the small program that starts the camera. Canon's updates to the 1.x versions do not contain one, so the camera keeps the one it has. R Mod knows those that have a file in [`config/boot_loader/r5`](../config/boot_loader/r5), which came with later updates. Which one a camera has from the factory is not known to us. If yours has another one, R Mod does not start on it, and the screen says so if it can ([message S3](#firmware-versions)). The build names the versions for which this is open.
- **An option that does not work on a version** leaves that version out; the build goes on and names it with the reason. If you asked for exactly that version, the build stops.
- **An option that only adds to others can be left out alone.** That is [`--scopes-fast-modes`](#diagrams-in-8k-mp4-and-fast-4k---scopes-fast-modes). It works on the same versions as the other video tools. Should a number that only it needs ever be missing for a version, the build goes on, also when you asked for exactly that version, and names it with the reason. There the image has all your other options, and 8K MP4 and 4K at 100p and 120p have no diagram, as without this option. In an image for several versions the camera decides that at each start, by the table of its version.
- **`xpan-crop` works on `2.2.1` only**, with or without a dump. Only that version has the known framing table, menu symbol and crop pages. Even with `--firmware all`, an XPan image contains no tables for other versions.
- **BootDisk has to be on already.** The checked card of R Mod Assistant that turns it on is for `2.2.1`; on another version it changes nothing.
- **Never change your camera's firmware to make a build fit.**

| Firmware of the EOS R5 | Sounds, screenshots, shutter count | Video tools | Tried on a camera |
| --- | --- | --- | --- |
| `2.2.1` | yes | yes | yes |
| `2.2.0`, `2.1.0`, `2.0.0`, `1.9.0`, `1.8.1` | yes | yes | no: prepared, not run on a camera yet |
| `1.7.0` and older versions with a file | yes, but for a few options that the build names | no: the video tools need firmware `1.8.1` or newer | no: prepared, not run on a camera yet |

The video tools are `--scopes`, `--video-menu`, `--quick-row`, `--false-color`, `--false-color-key`, `--marker-lines`, `--marker-frame`, `--histogram`, `--cie-diagram`, `--playback-scopes` and `--scopes-fast-modes`.

How it works: the sources use names for Canon's addresses. The linker puts in the numbers of `2.2.1`, and behind the image stand a list of all places with such a number and one table of differences for each version. At the start the camera picks its table and adds the differences to the loaded file, before anything is copied. The code is the same on every version, and nothing of the tables stays in memory: only the finished program is copied to its place. On `2.2.1` no table is read at all.

**Checks against damage.** For an image with several versions, at every start the camera checks the loaded program, the list and the table it needs with CRC-32 before it changes the first word: either all numbers go in, or none. Damaged tables do not matter on `2.2.1`, which does not use them. On the computer each version file carries a checksum over its own content; the builder and the app refuse a file that does not fit and name it. Only the files that a build needs are read: a damaged one stops the image for all versions and the one for its own version, while `--firmware 2.2.1`, `--rom`, `xpan-crop` and the other versions still build. A damaged file of a boot loader stops every version but `2.2.1`. A file in that folder whose name is no version, such as a copy that was left there, stops only the image for all versions. These checks find damage and mix-ups. They are **no signature**: they do not protect you from somebody who changes a file on purpose. The time for them is calculated, not measured on a camera: about 3 ms on `2.2.1`, about 40 ms on another version, where the whole boot loader is read as well.

**When R Mod does not start.** An image for several versions shows for 8 to 14 seconds what is wrong, then Canon's firmware starts as usual, if the image knows the way back on this boot loader. Two lines at the end give the firmware and the boot loader of the camera with their checksums (`UNKNOWN` if they are not in the image); quote them in a report.

| Code | On the screen | What it means | What to do |
| --- | --- | --- | --- |
| S1 | Program file is damaged. | The program or the list behind it has changed since the build. | Copy `autoexec.bin` to the card again. |
| S2 | Firmware not supported. | The checksum of Canon's program is not in the image. | Build an image for your version, if it has a file. |
| S3 | Boot loader not supported. | The firmware is known, but not together with this boot loader. This can happen on the 1.x versions, whose updates bring no boot loader. | Report the lines at the end. |
| S5 | System check failed. | Canon's program is not exactly the one that was compared, although its simple checksum fits. | Do not use R Mod on this camera. Report the lines at the end. |
| S6 | Firmware is supported. Its address table is damaged. | Everything else is right; the wanted and the found checksum are shown. | Copy `autoexec.bin` to the card again. |
| S7 | Address tables are missing. | Nothing stands behind the program: the copy was cut off there. | Copy the file again, or build it again. |
| S9 | Table does not match. | The tables belong to another build or another format. | Build the file again. |
| S10 | Camera not supported. | As S2, and the camera has the number of another model. | Use a file that was made for this camera. |

The checksums alone decide whether R Mod starts. Canon's number of the camera model is read only afterwards, to choose between S2 and S10; both show it (`UNKNOWN` if the camera has none).

S4 and S8 are not used. No message can appear when the first part of the file is damaged (the camera stays dark, as with a damaged `autoexec.bin` before), when the boot loader lacks the display steps that the message borrows (likely on another camera model), or in an image for one version (`--rom`, `--firmware 2.2.1`, `xpan-crop`). If the way back to Canon is not known, the text stays and says that the camera cannot start. When the screen stays dark, take out the battery and the card.

**Adding a version** is one new file, see [porting.md](porting.md#2-another-firmware-version-of-the-eos-r5).

---

## 3. Convert Your Audio Clips

This project bundles **no** audio files (no Windows XP or Mambo recordings) and performs **no** automatic normalization, trimming, or sample-rate conversion.

Prepare two separate `48 kHz`, mono, 16-bit signed little-endian PCM WAV files using `ffmpeg`:

```sh
ffmpeg -i startup-input.mp3 -map 0:a:0 -ac 1 -ar 48000 -c:a pcm_s16le startup-48k-mono.wav
ffmpeg -i shutter-input.mp3 -map 0:a:0 -ac 1 -ar 48000 -c:a pcm_s16le shutter-48k-mono.wav
```

- **Startup role (`--startup-wav`)**: Played once after Canon init returns and audio readiness passes.
- **Shutter role (`--shutter-wav`)**: Played by the `"r5shutter"` worker task when the release counter advances.
- **DMA alignment & size limit**: The builder embeds each WAV's `data` chunk unmodified and pads only the tail with up to 31 zero bytes to meet 32-byte DMA alignment. Total clip duration is **not** capped at an arbitrary number of seconds; instead, the linker and reservation guard enforce `_reserved_end < 0x002AC218` (`FW_OBJECTS_START`) while leaving at least `524,304` bytes (`0x80010`) of Canon user memory free (out of the `1,125,744`-byte pool starting at `0x001994A8`). If your combined clips exceed that budget, the build fails cleanly at the memory guard.

---

## 4. Build Offline

Run the portable offline builder (`shutter-feedback` is the default profile):

```sh
python3 tools/build.py \
  --rom /path/to/eos-r5-221-rom.bin \
  --startup-wav /path/to/startup-48k-mono.wav \
  --shutter-wav /path/to/shutter-48k-mono.wav \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --output build/r5-sound
```

Or build the silent experimental XPan crop profile (`--profile xpan-crop`; **no WAV files** — `--startup-wav` and `--shutter-wav` are forbidden):

```sh
python3 tools/build.py \
  --profile xpan-crop \
  --rom /path/to/eos-r5-221-rom.bin \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --output build/r5-xpan
```

To add the opt-in movie record indicator (a short generated cue when you press the Movie REC button), add `--record-indicator ding` to the `xpan-crop` command. Add `--record-stop-indicator dong` for a second cue when a take ends. See [Movie record indicator](#movie-record-indicator---record-indicator) below. Neither needs audio files, and both are off by default.

```sh
python3 tools/build.py \
  --profile xpan-crop \
  --record-indicator ding \
  --rom /path/to/eos-r5-221-rom.bin \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --output build/r5-xpan-indicator
```

To get the extras **without the XPan crop**, use `--profile extras` with at least one of `--record-indicator`, `--record-stop-indicator`, `--screenshot`, `--shutter-count`, `--marker-lines`, `--marker-frame`, `--false-color` and `--scopes` (no WAV files; `--false-color-key` goes with `--false-color`, `--video-menu` with `--scopes`, `--quick-row`, `--histogram`, `--cie-diagram` and `--playback-scopes` with `--video-menu`). It builds the same extras on the same resident runtime and leaves Canon's `16:9` option, framing, playback and review as they are. Two of these builds passed an owner check on 16 December 2026; see [Extras without XPan](#extras-without-xpan---profile-extras).

```sh
python3 tools/build.py \
  --profile extras \
  --rom /path/to/eos-r5-221-rom.bin \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --screenshot rate --record-indicator ding --record-stop-indicator dong \
  --output build/r5-extras
```

The builder reads the input files you select and writes only to your selected output directory. It does not format cards, modify raw boot sectors, activate camera flags, or contact a camera. Verify the output directory contains:

- `autoexec.bin` — finalized ML-formatted image (`0xE12FFF13` footer + zero 32-bit LE XOR).
- `build.json` — ROM/toolchain (and audio for `shutter-feedback`) provenance, reservation footprint, and SHA-256 digests.
- `symbols.json` and linker `.map` — exact resident symbol addresses for your build.

---

You can inspect the finalized image format and its SHA-256 before copying it:

```sh
python3 tools/image_format.py verify build/r5-sound/autoexec.bin
```

Compare the printed `sha256` with `build.json` → `format.sha256`. The footer/XOR check detects format corruption; it does not authenticate a downloaded payload or establish model compatibility.

## 5. Card Preparation

> [!WARNING]
> **The command-line builder does NOT write cards.** [R Mod Assistant](gui.md#step-5-get-your-card-ready) can write the two boot markers for you: opt-in, macOS only, and a **prototype that has not been tested on a real card** until the owner's first verification. Do **not** blindly run unreviewed raw-device commands or `dd` entire disk/partition images onto an SD card.

1. **Back up the card completely first**: Copy all existing photos, `DCIM`/`MISC` files, and verify hashes before touching boot sectors.
2. **Format the card in the camera**: Formatting erases everything on the card, so copy your photos and videos to your computer first. No tool in this project formats cards. The camera picks the filesystem (FAT32 on SD/SDHC, exFAT on SDXC). The baseline passed on `16 GB` FAT32 SDHC and full-capacity `128 GB` exFAT SDXC. The FAT32 offsets below apply to SDHC; the exFAT route is in [sdxc.md](sdxc.md#3-preparation-route-that-passed-the-first-trial). Do not shrink SDXC to `32 GB` as a workaround. Formatting removes the markers, so prepare the card again after every format.
3. **Keep native `BOOTDISK` markers distinct from Canon Basic `SCRIPT`**:
   - Canon Basic uses `SCRIPT` at offset `496` (`0x1F0`) plus `script.req`/`extend.m` — that is a **different** loader path.
   - Native `autoexec.bin` booting on FAT32 requires **both** ASCII markers in the **primary FAT32 boot sector** (and matching geometry):
     - `EOS_DEVELOP` (`11` ASCII bytes) at byte offset **`71`** (`0x47`)
     - `BOOTDISK` (`8` ASCII bytes) at byte offset **`92`** (`0x5C`)
   - On exFAT, `BOOTDISK` goes at `+122` and `EOS_DEVELOP` at `+130` of **both** boot regions, and both boot checksum sectors must be recomputed ([sdxc.md](sdxc.md#2-r5-221-native-exfat-markers-and-checksums)).
4. **Apply the markers** in one of two ways:
   - **R Mod Assistant (macOS):** in the [Get your card ready](gui.md#step-5-get-your-card-ready) step, choose the card from the list of detected SD cards (only removable cards in an SD card slot are offered) and press **Get this card ready**. It reads the card and backs up the MBR and the partition's first 24 sectors to a timestamped folder on your computer automatically, checking the backup by re-reading it. If the markers are already there it says so and writes nothing. Otherwise one dialog names the card, for example "Prepare EOS_DIGITAL (126.9 GB exFAT SD card)?". After OK it writes only the planned sectors: one on FAT32 (the backup boot sector stays unchanged, as on the lab card that booted, so a disk check may flag it) and four on exFAT. Root writes them only if the MBR and the boot area are exactly as read. It then reads every byte back, runs `diskutil verifyVolume` and mounts the card again. **Undo the last change** restores the latest backup with the same checks, also on a card that no longer mounts. Raw access goes through macOS's own `authopen`: macOS's authorization window grants access to just that card's whole-disk device for that step, and no code runs as root. It refuses anything unexpected, such as a card whose boot sectors don't look camera-formatted, a geometry mismatch or sectors other than 512 bytes.
   - **Any other reviewed native-marker workflow:** re-verify the target removable SD device and BPB geometry on your host OS before writing. Save a raw backup of the original boot sector(s) (both exFAT boot regions, and the MBR) before applying `EOS_DEVELOP` and `BOOTDISK`. Verify the written markers, the exFAT checksums and filesystem integrity (`fsck` / readback) afterwards.
5. **Copy `autoexec.bin`**:
   - Once the card's markers and sector backup are verified, directly copy your built `autoexec.bin` to the root directory of the card (`AUTOEXEC.BIN` / `autoexec.bin`), verify its SHA-256 matches `build.json`, and safely eject the card. R Mod Assistant's [Put the mod on the card](gui.md#part-2-put-the-mod-on-the-card) part of step 5 does this with a read-back check.

Neither the builder nor the assistant enables the camera's BootDisk setting, writes the camera's firmware or NVRAM, or formats or partitions a card.

---

## 6. Camera Test Procedure & Runtime Behavior

### Audio Profile (`shutter-feedback`)

1. **Before powering on**:
   - Disconnect any USB cable.
   - Ensure the battery is well charged.
   - Insert the prepared SD card (with camera powered off). For a controlled SDXC test, remove CFexpress so saved photos exercise the SD card.
2. **Startup**:
   - Power on the camera normally and listen for your **Startup** clip through the built-in speaker.
3. **Single-shot Shutter Feedback**:
   - Test **mechanical single-shot** captures after startup playback finishes.
   - If using autofocus, half-press to focus and wait for the camera's AF confirmation beep before completing the shutter press.
   - Note that the mechanical shutter's physical sound remains alongside speaker playback.
4. **Busy / Overlap Policy**:
   - A currently playing clip finishes naturally; there is no mid-clip cancellation or delayed replay queue.
   - If another shot occurs while playback is active or audio readiness is busy (`readiness_limit = 1`), that trigger is dropped cleanly.
5. **Diagnostic Notes (No Repeated `R5AUD001.TXT` Writes)**:
   - The default `shutter-feedback` feature profile intentionally **skips** writing `B:/R5AUD001.TXT` on boot to avoid duplicate FAT directory entries on repeated reboots.
   - Changing Canon's **Beep** menu setting (`0x80000023`) triggers an `R5O2` diagnostic snapshot in RAM (`DebugMsg`); it is a **diagnostic dump trigger, NOT an immediate mute control**.
   - Capture callbacks never play audio, wait, or perform file I/O.
   - Optional developer debugging (`DbgRA*.bin` RAM export via Canon Basic) is not required for normal playback.

### Silent XPan Profile (`--profile xpan-crop`)

1. With the camera off, insert the prepared SD card. For an initial controlled test, remove CFexpress and disconnect USB/HDMI. Added startup/shutter clips are disabled; Canon's own Beep setting is unchanged.
2. Select **RAW + Large JPEG** and **XPan** (the replaced 16:9 option) through the Shooting Menu or Q screen. Record the Auto-Rotate setting; the admitted playback scope uses effective rotation `r7=0` (for example Auto-Rotate Off or Computer-Only).
3. Take Full-frame control and XPan landscape/portrait photos. Check **automatic review immediately after the shot separately** from normal ▶ playback. Record which guide/mask appears first, the display used, orientation and any visible delay. With the current profile an XPan shot should show XPan bars at once with no 16:9 outline, a Full-frame shot its stock review, and a burst the stock review without bars (by design). This was verified on a private lab build on 18 November 2026, and the public `xpan-crop` + `ding` image passed the same check that day. **JPEG only (RAW off):** the immediate review of a Large JPEG XPan shot should now look the same as with RAW + JPEG, with no vertical stretch ([#31](https://github.com/WhiteAvocad0/r-mod/issues/31)). On 23 November 2026 the public release-candidate image `e2e7048d`, which has the same code as this version, reviewed JPEG-only XPan photos correctly in the owner's fresh-boot check and in a full repeat of a long session. One stretched review late in the first long session has not been reproduced and remains an open observation. M/S JPEG XPan shots, bursts and the EVF review are expected to keep the stretched stock review ([details](xpan.md#31-jpeg-only-review-31)). **RAW only:** a RAW-only XPan shot should show the bars from the first review frame; older versions showed an unbarred 3:2 frame first and the bars about 0.3 s later. This was seen on a private lab build on 23 November 2026 (two RAW-only XPan shots, with RAW + L, JPEG-only and RAW-only 3:2 controls); the public image with this change is not yet camera-checked, and RAW + M/S JPEG, cRAW and the EVF review were not exercised ([details](xpan.md#32-raw-only-review)).
4. Open each XPan photo in normal ▶ playback for the first time and inspect it before navigating away/back. Check rear LCD and EVF, landscape and portrait, LCD↔EVF switching, and that the Full-frame control retains its normal framing. The owner reported the private `4838eb81` four-case normal ▶ session working on 17 November 2026; the **public repackaged image is still hardware-untested**.
5. Check saved JPEG dimensions and RAW crop metadata using the [documented AspectInfo fields](xpan.md#stored-crop-tags). Other still qualities/modes (M/S/C-RAW/burst/movie), active in-camera rotation `r7!=0`, and cached orientations outside `{0,2}` remain unverified or declined.
6. Wait for card activity to stop before power-off/removal. Submit text hashes/observations through the [XPan report form](https://github.com/WhiteAvocad0/r-mod/issues/new?template=xpan-test-report.yml); **do not upload ROM dumps, photos or card images**. Optional Canon Basic debug exports are not a prerequisite for this visual test.

### Extras without XPan (`--profile extras`)

`--profile extras` builds the opt-in extras of `xpan-crop` (the [movie record indicator](#movie-record-indicator---record-indicator), the [one-press screenshot](#one-press-screenshot---screenshot) and the [shutter count](#shutter-count-in-the-menu---shutter-count)) **without the XPan crop**. Only this profile has the [framing lines](#framing-lines-over-the-live-picture---marker-lines---marker-frame), the [false color](#false-color---false-color) with its [key](#key-to-the-colors---false-color-key) and the [waveform and vectorscope](#waveform-rgb-parade-and-vectorscope---scopes) with a [page in the menu](#page-for-the-video-tools---video-menu) for all of them, a [quick row](#quick-row---quick-row) over the live picture, and with a [histogram](#histogram-as-a-diagram---histogram) and a [CIE diagram](#cie-diagram---cie-diagram) as further diagrams, all of them [in playback](#diagrams-in-playback---playback-scopes) too. How to read and set these video tools is in their user guide: [English](../src/experimental/video_tools/docs/user-guide.md), [简体中文](../src/experimental/video_tools/docs/user-guide.zh_CN.md), [Español](../src/experimental/video_tools/docs/user-guide.es.md), [Deutsch](../src/experimental/video_tools/docs/user-guide.de.md), [Français](../src/experimental/video_tools/docs/user-guide.fr.md). Each extra is selected on its own; the profile needs at least one of them, and `tools/build.py` refuses `--profile extras` with every option absent or `off`. `--startup-wav` and `--shutter-wav` are forbidden, as in `xpan-crop`. Every existing `--profile xpan-crop` command line builds what it built before.

- **What is in the image.** The same boot handoff, private MMU root, headless worker and report export as `xpan-crop`, two runtime hooks (the second-core check in the boot page at `0xE0100C54` and the report refresh at `0xE02A73E6`) and the hooks of the selected extras. No crop module, menu entry, framing row, menu vector or crop hook is linked; the build fails if any crop symbol is.
- **Sizes.** `3` hooks, `3` pages, `3` L2 tables and `122` witness pages with either or both record cues; `5/5/5/142` with the screenshot; `6/6/6/144` with the cues and the screenshot; `3/3/3/131` with the shutter count alone; `7/7/7/152` with all of these. The framing lines add one hook and one page, and an L2 table unless the screenshot has it already; the false color and its key add only compared pages. The waveform, parade and vectorscope add five hooks and four pages.
- **ROM admission** is the base R5 `2.2.1` admission, the `3` boot MMU table slices, all `156` XPan code pages (the runtime hooks sit in two of them, and the screenshot calls Canon code in pages only this list covers), the `3` single functions that the shared hooks call, and the regions of the selected extras. The menu vector resource and the framing table are not read; the framing table's page is still one of the `156`.
- **Screenshot difference.** Without the crop there is no playback cache that recognises an XPan photo. If an XPan photo from an earlier `xpan-crop` build is shown when the JPEG is made, Canon's Resize starts on it and the dry run cancels it: a click, then three low bips, and no JPEG. The last good photo is not substituted. Show a 3:2 JPEG photo and press INFO.
- **Evidence boundary.** On 16 December 2026 two `extras` images passed an owner check on one R5 (64 GB exFAT card): `b02aa6c6` (both record cues, the screenshot and both counts) and `56302b95` (both counts alone). On the first, the start `ding` sounded, RATE in ▶ gave a 2400×1600 JPEG, a burst was saved without gaps, and photos taken in `16:9` kept Canon's stock crop. **Not confirmed on an `extras` image:** the `dong`, RATE outside ▶, RATE on an XPan photo, and the cues or the screenshot on their own. Every other selection of these has host tests only; each video tool has its own evidence boundary below. Treat the first boot as a test: use a card you can remove, and check that the camera starts, that `16:9` and ▶ behave as stock, and then the extras you chose.

### Movie record indicator (`--record-indicator`)

Issue [#14](https://github.com/WhiteAvocad0/r-mod/issues/14) adds two independent options for `xpan-crop` and for [`extras`](#extras-without-xpan---profile-extras) (the same cues without the XPan crop). Both are **off by default**, and with both `off` the build links none of their code:

- `--record-indicator {off,ding,chirp2,2k150loud}`: a **start cue** when you press Movie REC.
- `--record-stop-indicator {off,dong}`: a **stop cue** once when a take ends.

You can use either one alone or both together. The cues are:

| Option | Choice | Cue | Length |
| --- | --- | --- | --- |
| both | `off` (default) | none | — |
| start | `ding` | struck-bar chime, 2093 Hz with partials at 5768 Hz (−9 dB) and 11311 Hz (−18 dB), exponential decay | 250 ms |
| start | `chirp2` | 1760 Hz then 2637 Hz, 20 ms gap | 120 ms |
| start | `2k150loud` | single 2 kHz tone | 150 ms |
| stop | `dong` | two struck-bar notes falling a fifth: G6 1568 Hz for 90 ms, then C6 1047 Hz for 160 ms, each with a partial at 2.756× (−9 dB) | 250 ms |

All cues are generated by integer code in the camera (`tone_gen.c`), 48 kHz mono, about −0.5 dBFS peak, never clipped. Each cue gets its own 32-byte-aligned buffer (24,000 bytes for `ding` or `dong`). No audio file is read or bundled.

For the start and stop cues together:

```sh
python3 tools/build.py --profile xpan-crop \
  --rom /path/to/eos-r5-221-rom.bin \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --record-indicator ding --record-stop-indicator dong \
  --output build/r5-xpan-indicator
```

**Evidence boundary.**

- **Start cue.** The owner tested the `ding` on the REC press on a private lab build on 18 November 2026 ("worked correctly": the cue over at least five takes in one boot, clip playback and the AF beep). Earlier private runs had 5/5 and 7/7 cues settle without errors. `chirp2` ran in a private A/B trial with the same press trigger. `2k150loud` ran on an earlier private build that used a later trigger, the start request; neither has run in this public configuration. The public `ding` image `0adff001` (built from `05e9612`) played the cue in a short owner check on 18 November 2026.
- **Stop cue.** On 18 November 2026 the owner tested private lab build `fbf31293` (`ding` at the press, `dong` at the end of a take) and reported: "Tested, inserted, and confirmed that the dong works perfectly good." The lab's camera test plan for that build was three takes, a quick start-and-stop take, clip playback checked for the dong, and the AF beep; results per item and counter dumps were not recorded. The public port follows that build's trigger and state machine. The public `ding` + `dong` image `01956513` (built from `f4b2848`) then passed a short owner check on 18 November 2026: boot, XPan framing and review, the ding and dong over 2–3 takes, a clip played to the end without the dong, and the AF beep ("done testing, and all passed").
- **Every indicator build from this version is a new image.** That includes `ding` alone, because it now links the stop-capable worker even when no stop cue is selected. The `0adff001` check does not cover it. `--record-stop-indicator dong` without a start cue has not run on hardware in any form.

How the start cue behaves:

1. The cue plays when Canon's movie button handler accepts a REC press (RecState `0 -> 1`). Other start paths (touch REC, remote, self-timer, timelapse) are not expected to cue, because the trigger counts only this handler's press. This is untested.
2. The worker submits it within one 20 ms tick through Canon's own speaker API. If the speaker is busy it retries for about 200 ms, then drops the cue. A cue is never replayed late, and it is dropped if recording has already stopped or the start was refused.
3. Several presses while a cue is pending or playing count as one cue.
4. **The cue is quiet in the recorded clip.** In private trials the press-triggered ding reached only about −32 dBFS in the clip (its tail), against about −15 dBFS for a cue that an earlier lab build triggered later, at the start request. The speaker is acoustically picked up; it is not mixed into the movie track.
5. A Canon sound requested during the first ~60 ms of the 250 ms ding can cut the ding short. Canon's AF beep still worked in the private trial.
6. If the speaker never confirms a cue within about 500 ms, the indicator disables itself until the next power cycle (fault `3` in the counters below). This stops both cues.

How the stop cue behaves:

1. It plays once per take, when RecState returns to idle (`0`) after the normal confirmed start (`2 -> 3` from the movie start sequence) of the same take. In private hardware logs, manual stops and the automatic time-limit stop follow the same RecState sequence. An error ending (`3 -> 0`) also counts, but that comes from ROM reading only.
2. A start that never reached recording (refused, cancelled, or a start error before recording began) gives no dong. Timelapse and streaming takes give none either. A take started some other way that reaches the normal confirmed start would get a dong without a ding. This is untested.
3. The dong waits until Canon's audio controller (AudioCtrl) has left its recording state `5`. It plays only in AudioCtrl state `4` or `1`, retries for about 200 ms, and is then dropped, never late.
4. One cue plays at a time, so the dong never overlaps the ding. A new REC press drops a pending dong. A take that ends before its ding could play drops that ding, and a take that ends while its ding is still playing loses its dong. A REC press while the dong is still playing (within about 0.3 s) loses that take's ding.
5. How long after the stop press the dong comes is not measured. It plays when Canon returns RecState to idle after the clip is finalized, within one 20 ms tick. Like the ding, a Canon sound in the first ~60 ms of the dong can cut it short; an AF half-press right after stopping may do that.

Both cues use the same single `GUI_SetRecordingState` observer hook and the same fingerprinted pages, so any selection has `41` hooks, `23` pages, `10` L2 tables and `145` witnesses. The build refuses an image that falls below Canon's heap floor. With the reference ROM, `ding` plus `dong` leaves `883,224` bytes against the `524,304`-byte floor.

Optional counters: the build appends five `R5T1` DebugMsg rows to the existing report bundle. From a developer KUWA RAM export you can decode them with:

```sh
python3 src/experimental/xpan/tools/record_indicator_log.py path/to/DbgRA001.bin --build build/r5-xpan-indicator
```

They count presses, submissions of both cues, settled/stopped/rejected/timeout outcomes and drops. The stop row counts ended takes (`W=`), dong submissions (`B=`), and dongs dropped because another cue was in flight (`K=`), a new press arrived while the dong was pending (`H=`), or RecState was not idle at its tick (`I=`; in a build without a start cue a new take lands here). The hook counts the end before Canon stores it, so a rare worker tick in that window drops the dong; `I=` counts this. The counters record what the worker saw, not what was audible. Exports from builds before the stop cue (four rows, such as `0adff001`) decode only with the decoder of their own source version.

### One-press screenshot (`--screenshot`)

`--screenshot rate` (an option of `xpan-crop` and of the [`extras`](#extras-without-xpan---profile-extras) profile, off by default) makes RATE in ▶ save a 2400×1600 JPEG of the whole screen next to your photos. RATE in live view or a menu saves the screen, and the JPEG follows by itself about 2.5–3 s after you next open ▶ (the camera presses INFO for you; any button you press first cancels that, and INFO then delivers it). Create the folder `DCIM/R5SHOTS` on the SD card before the first use. Add it to any `xpan-crop` command, alone or with the record cues:

```sh
python3 tools/build.py --profile xpan-crop \
  --rom /path/to/eos-r5-221-rom.bin \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --screenshot rate \
  --output build/r5-xpan-screenshot
```

Test it like this: show a JPEG photo full screen in ▶, press RATE once, wait for the click, and check that a new 2400×1600 JPEG appears after it. Then press RATE once in live view: you should hear a click and get no JPEG yet; press ▶, touch nothing, and check that the information display changes once and a new 2400×1600 JPEG of the live-view screen appears about 2.5–3 s later. Repeat with a joystick move right after ▶: nothing should happen on its own, and INFO should then deliver the JPEG. Finally show an XPan photo in ▶ and press RATE: after one 3:2 screenshot this session, it should give a JPEG (made from that last good photo) instead of bips. The sounds, the files it writes and the evidence boundary (screenshot code identical to the public RC image `e2e7048d` checked on camera on 23 Nov 2026; this exact image was not separately camera-run) are in [docs/screenshot.md](screenshot.md).

### Crop ratio set in the camera (`--crop-ratio`)

`--crop-ratio camera` (an option of `xpan-crop`, off by default) gives the XPan crop five presets that you choose and change in the camera. Each has a ratio and a name:

```sh
python3 tools/build.py --profile xpan-crop \
  --rom /path/to/eos-r5-221-rom.bin \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --crop-ratio camera \
  --output build/r5-xpan-presets
```

- **Choose one.** Press **INFO** for the next preset: in the Quick Control screen (`Q`) with live view, at the aspect ratio item with XPan chosen, or in the **Cropping/aspect ratio** menu on the XPan row. The XPan button shows the ratio, for example `2.34`. At 2.71 it shows XPan.
- **Change the one in use.** Press the **trash button** on that menu row. The camera's keyboard opens:

  | You type | Result |
  | --- | --- |
  | `21:9 Cinema` | ratio and name |
  | `21:9` or `2.39` | new ratio, no name (shown as "Crop") |
  | `Cinema` | new name, same ratio |

- **Limits.** Ratios from `16:9` to 4:1. `3:2` and other narrower ones are refused; Canon's own are still in the menu. XPan takes the place of Canon's `16:9` there, so type `16:9` into a preset to get it back. A name starts with a letter and has up to 8 characters.
- **Saved on the card.** The presets are kept in `RMOD.CFG` on the SD card and come back about a second after the start. Until then the ratio is 2.71:1 and can't be changed. Delete the file to get the first five back: 2.71, 2.99, 4.00, 2.00 and 2.39.
- If a change is refused, the menu line says why, once. `Busy (n)` means that the camera is recording or still working on a photo, or that the presets are not read yet.

**Evidence boundary:** checked on one R5 on 17, 20 and 24 December 2026, with English menus: choosing, typing, names, refusals, power-off, and photos at 16:9, 1.85, 2.00, 2.34, 2.39, 2.99 and 4.00. Not checked: other cameras, other languages, and processing a RAW in the camera after changing the ratio. Photos taken at another ratio show without the XPan bars in playback of a build without this option. Details: [xpan.md](xpan.md#34-ratio-set-in-the-camera---crop-ratio-camera).

### Shutter count in the menu (`--shutter-count`)

`--shutter-count total` or `--shutter-count both` (an option of `xpan-crop` and [`extras`](#extras-without-xpan---profile-extras), off by default) shows the camera's lifetime counters on the Setup menu page that has **Firmware**. It can be the only option of an `extras` build:

```sh
python3 tools/build.py --profile extras \
  --rom /path/to/eos-r5-221-rom.bin \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --shutter-count total \
  --output build/r5-shutter-count
```

| Choice | Menu line | Takes the place of the name |
| --- | --- | --- |
| `total`, `both` | `Total shots: 113,356` | Manual/software URL |
| `both` | `Mechanical shutter: 95,595` | Certification Logo Display |

- **Total shots** counts every picture, mechanical and electronic. It is the number Canon stores in the photos as the shutter count.
- **Mechanical shutter** is Canon's own counter. Canon updates it one photo late and has the full number only after the next start, so once it has moved since the start the mod shows it plus one. After a single mechanical photo it can still be one low, until the next photo or the next start.
- **The mechanical number is not a photo count.** On the tested R5 single photos added one each, but bursts added more: 10 photos in Continuous Low added 18. Canon's number was the same after a restart, so it isn't a display error; why Canon counts this way is unknown. Electronic photos, a movie and turning the camera off and on added nothing. That camera leaves its shutter open when it is off; according to [Magic Lantern's notes](https://github.com/reticulatedpines/magiclantern_simplified/blob/dev/src/property.h), closing it at power-off adds one and a manual sensor cleaning adds three (not tested here). Use **Total shots** for the number of photos.
- Both menu items still open Canon's own screens. Only the name in the list changes.
- The numbers are read each time the camera builds the menu page, so they are there the first time you open it. While the page stays open they don't change.
- **English menus only.** In any other camera language you see Canon's names.
- **Read-only.** The mod asks Canon for the two numbers and never changes them, and it writes no file. The builder refuses an image that names one of the Canon functions known to change a counter.

**Evidence boundary:** all camera checks ran on one R5, with English menus. A private lab build showed both lines on 2 December 2026. On 16 December 2026 the code here ran in three images: `b02aa6c6` (both recording sounds, the screenshot and both counts, no XPan), `56302b95` (the counts alone) and `45e22528` (the first of these with XPan). The source files that only describe the test status changed afterwards, so a build from this version has another SHA-256.

- The lines were there on the first opening of the page, and the total matched the count stored in the photos after single photos and bursts.
- Canon's names came back in another camera language, and both items still opened Canon's screens.
- The count-only image also carried on normally after the card door was opened, after auto power-off and after a quick restart, and it still started after **Erase images → All images** in the camera. (**Format card** removes the mod.)
- Not checked: other cameras, other burst speeds, the electronic first-curtain mode, and long use.

### Framing lines over the live picture (`--marker-lines`, `--marker-frame`)

Yellow lines that help you frame, over the live picture on the rear screen and in the viewfinder. Two options of [`extras`](#extras-without-xpan---profile-extras), both off by default; use either one or both:

```sh
python3 tools/build.py --profile extras \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --marker-lines both --marker-frame 2.39 \
  --output build/r5-framing-lines
```

| Option | Choices | What you see |
| --- | --- | --- |
| `--marker-lines` | `center`, `grid`, `both` | a small cross on the middle of the picture; two upright and two level lines at the thirds |
| `--marker-frame` | `2.39`, `1.85`, `1:1`, `4:5`, `9:16` | two lines at the edges of the part that you would keep for this ratio (width to height) |

- **Software only.** R Mod calculates where the lines go, and Canon's own code draws them on the layer of the AF frames. No unit of the camera's hardware is used for it.
- **Never in the photo or the movie.** The lines are only on the camera's screens.
- For photos (3:2, 16:9, 4:3, 1:1) and movies (16:9, 17:9), also while you record. They follow the recorded part of the picture: with 1:1 chosen in the camera, the cross is on the middle of the square.
- **Always on,** unless the build has [`--scopes`](#waveform-rgb-parade-and-vectorscope---scopes) too: then an entry of Canon's Setup menu switches them, or a row of the [page for the video tools](#page-for-the-video-tools---video-menu).
- **Not shown** while a photo is magnified, in playback and over HDMI. With a ratio that the picture has already, `--marker-frame` shows nothing.
- Not with the XPan crop, and not with custom sounds.
- They need firmware `1.8.1` or newer ([versions](#firmware-versions)).

The options set the yellow lines that you see at the start. In a build with the [page for the video tools](#page-for-the-video-tools---video-menu) every line can be chosen and changed in the camera, on the page [Markers](#markers): also dots, single lines through the middle, 16 ratios, dark masks, a safe area and three frames of your own.

**Evidence boundary:** on an EOS R5 with `2.2.1` the lines were shown in 16 movie modes, in standby and while recording, by an automatic test, and a person saw them over the live picture. Each aspect ratio of photos and the other choices have run in host tests only. [Test results](../src/experimental/video_tools/docs/tested.md).

### False color (`--false-color`)

Six colors over the live picture of a movie show at a glance how it is exposed ([user guide](../src/experimental/video_tools/docs/user-guide.md#8-false-color)). An option of [`extras`](#extras-without-xpan---profile-extras), off by default:

```sh
python3 tools/build.py --profile extras \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --false-color both \
  --output build/r5-false-color
```

`lcd` is the rear screen, `vf` the viewfinder, `both` the two. In a build with the [page for the video tools](#page-for-the-video-tools---video-menu) this is only the value at the start: the page [False Color](#false-color) has it as a row, and the kind of picture too.

| Color | Meaning |
| --- | --- |
| purple | black, nothing is left there |
| blue | just above black |
| green | 18 % gray |
| pink | one stop brighter than that, light skin |
| yellow | just below the end |
| red | white, nothing is left there |

Everything between them stays as it is.

- **Works with Canon's hardware.** Behind the picture of each display the camera has a unit that compares every point with eight ranges of brightness and paints them. Canon's zebra uses two of them. R Mod sets the levels and colors of the six free ones, through Canon's own functions; the unit does all the comparing and painting, at every picture. No processor time is spent on the picture.
- **Canon's menu item Zebra switches it.** With the zebra on, the colors are there; with the zebra off, they are gone. Canon keeps that choice after power off. The stripes of the zebra are on top of the colors: with only Zebra 2 at 100 % they are in the way the least.
- **Only in movie mode,** in standby and while you record, and only over the live picture. They go away in the menus, in the setting screens and in playback.
- **Never in the movie, and not on HDMI.** The unit stands on the way to the camera's own displays, behind the place where the recording is taken from.
- The levels follow the picture: Canon Log 3 and Canon Log by their published curves and by the ISO speed, HDR PQ by its standard. The camera's own tone curve is not published; for it the levels are a choice that was not compared with a gray card.
- Not with the XPan crop, and not with custom sounds.
- It needs firmware `1.8.1` or newer ([versions](#firmware-versions)).

**Evidence boundary:** on an EOS R5 with `2.2.1` the colors were on in 16 movie modes, in standby and while recording, by an automatic test. Their levels were not compared with a gray card. [Test results](../src/experimental/video_tools/docs/tested.md).

### Key to the colors (`--false-color-key`)

Six small fields at the upper left of the live picture say what the colors of [false color](#false-color---false-color) mean. An option of its own, off by default, only together with `--false-color`:

```sh
python3 tools/build.py --profile extras \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --false-color both --false-color-key on \
  --output build/r5-false-color-key
```

Each field has its color and a word, from dark to bright: `Black`, `Low`, `18%`, `+1`, `High`, `Clip`.

- **It comes and goes with the colors,** on the rear screen or in the viewfinder, so Canon's menu item Zebra switches it too. It also goes while Quick Control or a message of Canon's is on the screen.
- **Drawn by the camera's own window system,** as a small dialog like Canon's histogram. It takes no button and no finger. Canon's window system finds its dialogs in a table; R Mod puts a longer copy of that table in its place, in memory only. After power off nothing of it is left.
- **When Canon's side is not as expected,** or has no free timer, there is no key. R Mod looks again a few seconds later, for as long as the camera runs; the false color itself does not depend on it.
- Never in the movie, and not on HDMI. The words are English in every menu language.
- It needs firmware `1.8.1` or newer ([versions](#firmware-versions)).

**Evidence boundary:** host tests only. No camera test has looked at the key yet.

### Waveform, RGB parade and vectorscope (`--scopes`)

A diagram over the live picture of a movie shows how bright the picture is, or its colors ([user guide](../src/experimental/video_tools/docs/user-guide.md#3-waveform)). An option of [`extras`](#extras-without-xpan---profile-extras), off by default, for firmware [`1.8.1` or newer](#firmware-versions):

```sh
python3 tools/build.py --profile extras --firmware 2.2.1 \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --scopes on \
  --output build/r5-scopes
```

The image has all three diagrams. **You choose in the camera:** on the page of Canon's Setup menu that has **Firmware**, the entry **Manual/software URL** has another name now, and each press of SET goes to the next line of this table:

| Name of the entry | What it shows |
| --- | --- |
| `Scope: Waveform` | How bright each part of the picture is. Left to right is left to right in the picture, the bottom is black, the top is white. |
| `Scope: RGB parade` | The same three times side by side: how much red, green and blue. |
| `Scope: Vectorscope` | The colors. The direction from the middle is the color, the distance is how strong it is. Gray, black and white are in the middle. |
| `Scope: Off` | Nothing. When the menu closes, Canon's hardware for it stays closed too, and the camera loads its own list of who may use the memory again, as without R Mod. |

#### How to read the diagram

A bright place in the diagram means that many points of the picture are like that. Gray lines below the trace help to read it:

- **Waveform and parade:** lines with their numbers at 0, 25, 50, 75 and 100 percent of the picture signal. In Canon Log and Canon Log 3 they stand where these curves have 0 and 100 percent (codes 64 and 940 of 1023), so a part of the diagram is above and below them.
- **Vectorscope:** a box with letters where each color of a 75 % color bar has to be: `R` red, `Mg` magenta, `B` blue, `Cy` cyan, `G` green, `Yl` yellow. The cross stands on gray: a white wall that lies beside it has a color cast. The line between `R` and `Yl` is the usual line for skin, light or dark; it stands at the same place in every kind of picture, 33 degrees left of the upper half of the cross. The places are calculated from the published standards: BT.709 for the normal picture, BT.2020 for Canon Log, Canon Log 3 and HDR PQ.

#### Hardware, conditions and limits of the diagrams

- **Works with Canon's hardware.** The EOS R5 has the waveform unit of Canon's cinema cameras, but no menu for it. The unit looks at every point of the live picture, counts, and writes the diagram into memory; a layer of the display shows it. R Mod opens the unit together with the live view, gives it its settings through Canon's own functions, and hands it a new piece of memory for each diagram. The processor never looks at the picture: it only writes the lines and letters into the finished diagram. Some other models probably do not have this unit: [list](porting.md#which-models-have-a-waveform-unit).
- **When no diagram is possible, the name of the entry says why:** `Waveform: movie mode only`, `: not with HDMI`, `: camera too hot`, `: not in 8K/4K 100p` or `: fault, retrying`. The last two stand there after the live view has been open, and until a diagram is shown again. For developers, Canon's own log in the camera's memory gets a row `R5SC` with the reason in numbers ([meaning](addresses.md#14-waveform-and-vectorscope-opt-in---scopes)).
- **Framing lines in the same build get a switch.** With [`--marker-lines` or `--marker-frame`](#framing-lines-over-the-live-picture---marker-lines---marker-frame) the entry **Certification Logo Display** is called `Markers: On` or `Markers: Off`, and SET switches the lines. Canon does not show this entry in the fully automatic modes.
- **Both choices are kept** after power off, in the file `RMODTOOL.CFG` on the SD card and once more in `RMODCOPY.CFG`. They are written one after the other when the menu closes, or two seconds after the last change while the menu stays open, and each is read again to see that it is right. Nothing is begun on the card while a clip is recorded or a photo is saved. When the card cannot be written, R Mod tries it again after 1, 2, 4, 8 and then every 16 minutes; the choice counts all the same until power off. Without the first file, or when it is damaged, the second one counts; without both, the waveform and the lines are on. If the power goes before the files are written, the change is lost and the choice before it comes back.
- **Two of Canon's screens cannot be opened** while R Mod runs: the web address of the manual, and the certification logos if the build has framing lines. Without the card they are back.
- The names are English in every language of the camera.
- **Not together with `--shutter-count`:** that option shows its number in the same entry, and the build is refused. With the [pages for the video tools](#page-for-the-video-tools---video-menu) both fit into one build.
- **Canon's INFO button hides the diagram.** It is there on each page of displays, and away on the page without any. That page has to be switched on in Canon's menu for the INFO button.
- **Only in movie mode, on the rear screen,** in standby and while you record. It goes away in the menus, in Quick Control, in playback, and while the picture is magnified. In the viewfinder only with the [pages for the video tools](#page-for-the-video-tools---video-menu).
- **Never in the movie, and not on HDMI.** With a display on the cable the unit stays closed.
- **Not in 8K MP4, and not in 4K at 100p and 120p.** Canon runs the live view there through a path with two outputs at the same time, and this path never connects the waveform unit. In all other movie modes, 8K RAW too, it has one output, and the unit is opened together with it. The option [`--scopes-fast-modes`](#diagrams-in-8k-mp4-and-fast-4k---scopes-fast-modes) adds a second way for these modes.
- **Not in photo mode.** Two of the four hardware blocks that the diagrams need have no power in the photo live view. A block without power must not be touched, because that stops the camera, so R Mod leaves the unit closed.
- **The recording comes first.** When the camera's recording buffer is more than three quarters full, the unit stops until the clip has ended. It also stops while the camera warns of heat.
- After a fault the diagram goes away and comes back by itself, after 2, 5 and then every 10 seconds.
- It stands at the right, beside Canon's symbols there, over a dark ground through which the picture can be seen; 512 x 256 points for the waveform, 384 x 256 for the parade, 256 x 256 for the vectorscope. Side, size, gain and how much of the picture it hides can be chosen on the [pages for the video tools](#page-for-the-video-tools---video-menu) only; a waveform or parade is half as large there until 2x is chosen. The brightness of the trace cannot be set as a whole; [`Attack`](#page-for-the-video-tools---video-menu) on these pages lifts small bright things only.
- It needs firmware `1.8.1` or newer. On all versions but `2.2.1` it is prepared, not run on a camera yet. A build for an older version is refused with that reason; a build without `--firmware` leaves the older ones out.
- Not with the XPan crop, and not with custom sounds.

**Evidence boundary:** on an EOS R5 with `2.2.1` an automatic test showed the waveform, the RGB parade and the vectorscope in 14 movie modes, in standby and while recording. In a run of long clips they stayed on for 25 and 15 minutes in Full HD and 5 minutes in 8K MP4, as fast at the end as at the begin. A person saw the waveform and the vectorscope over the live picture. A later test, in a build without the quick row, histogram, CIE diagram and playback, showed that the settings are written about 0.2 seconds after the menu has closed, two seconds after a change while it stays open, and after a clip but not in it; and in 4K at 30p that Canon's memory lists have the unit only while a diagram is chosen. With `--quick-row` they always have it. With all diagrams off nothing changed in the memory of the diagrams in 8K MP4 at 30p, in 4K at 120p and in 4K at 30p, in standby and while recording; a write of the same content, or one that is changed back between two looks 0.7 seconds apart, would not be seen. REC or a power off in the middle of a write was not tried. Nobody has compared the values with a known signal on a camera. [Test results](../src/experimental/video_tools/docs/tested.md).

### Page for the video tools (`--video-menu`)

Sets the video tools of a build on pages of their own in Canon's menu, with the keys, the dials and touch, instead of one entry for each tool ([user guide](../src/experimental/video_tools/docs/user-guide.md#14-menu-pages)). An option of [`extras`](#extras-without-xpan---profile-extras), off by default, for firmware [`1.8.1` or newer](#firmware-versions). It needs [`--scopes`](#waveform-rgb-parade-and-vectorscope---scopes):

```sh
python3 tools/build.py --profile extras \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --firmware 2.2.1 --scopes on --video-menu on \
  --false-color both --false-color-key on --marker-lines both \
  --output build/r5-video-tools
```

In the Setup menu the entry **Battery info.** is called `Assistance Functions`. SET opens the first page. SET on a row opens its list, the dial chooses, SET takes the value, and MENU leaves the list with the old one. Some rows open a page of their own, and MENU goes back from there. A gray row has no effect now; SET on it says why.

Two pages stand side by side, **Assistance Functions** and **Extended Settings**, with both names in the line at the top. The main dial or a tap on a name goes from one to the other.

#### Assistance Functions

| Row | Values | What it sets |
| --- | --- | --- |
| `WFM: LCD` | On, Off | The diagram on the rear screen. Gray outside movies, but not with [`--playback-scopes`](#diagrams-in-playback---playback-scopes). |
| `WFM: VF` | **Off**, On | The diagram in the viewfinder. Gray outside movies as well. With both Off Canon's hardware for it stays closed from the next live view on. |
| `WFM Opacity Level` | Standard (60%), 100%, 80%, 60%, 40%, 20% | How much of the picture the diagram hides. |
| `WFM Function` | Waveform Monitor, Vectorscope; with [`--histogram`](#histogram-as-a-diagram---histogram) also Histogram, with [`--cie-diagram`](#cie-diagram---cie-diagram) also CIE Diagram | Which diagram. |
| `Waveform Settings`, `Vectorscope Settings` | | Open the pages below. |

#### Waveform Settings

| Row | Values | What it sets |
| --- | --- | --- |
| `Size: LCD/VF` | Normal, 2x, Fullscreen | 256 x 128, 512 x 256 or 1024 x 512 points of the display; RGB and YPbPr three quarters as wide. Fullscreen stands in the middle of the picture and covers most of it. The display enlarges the diagram, so no size costs more work. |
| `Position` | Right, Left | The side of the picture on which it stands. Gray with Fullscreen. |
| `Type` | Line, Line+Spot, Select Line, RGB, YPbPr | One trace of the brightness; the same with a [spot](#spot-of-the-picture); the trace of [one line](#one-line-of-the-picture) of the picture; red, green and blue side by side; or brightness, blue and red difference side by side. In the last two of these the middle of the height means no color. |
| `Gain` | 1x, 2x, 4x | All levels, half of them or a quarter of them fill the height, so small differences are easier to see. |
| `Vertical Scale for HDR` | IRE, PQ/HLG | What the lines and numbers of an HDR PQ picture stand for: percent of the signal, or [brightness in nits](#brightness-in-nits). Other pictures always have percent. |
| `Y Position` | 0%, 15%, 30%, 45%, 50%, and with 4x 60%, 75% | The level at the bottom of the diagram. Gray with Gain 1x. |
| `Select Line` | a number, usually 0 to 1079 | Which line of the picture the type Select Line shows. SET opens a [page](#one-line-of-the-picture) for the number. Gray and without a number with the other types. |
| `Scale` | On, Off | The gray lines with their numbers: every 25 percent, every 10 with Gain 2x, every 5 with 4x. |

#### Vectorscope Settings

| Row | Values | What it sets |
| --- | --- | --- |
| `Size: LCD/VF` | Normal, 2x, Fullscreen | 256 x 256 points of the display, or 512 x 512 at the side or, with Fullscreen, in the middle of the picture. Gray with Gain 4x: the display has not been seen to enlarge the diagram eight times. |
| `Position` | Right, Left | As above. |
| `Type` | Normal, Spot | The colors of the whole picture; or the same with a [spot](#spot-of-the-picture). |
| `Gain` | 1x, 2x, and with Size Normal 4x | Shows the middle of the diagram larger in the same window, for weak colors. The circle and the boxes lie outside then; the cross and the line of skin tones stay. The size of the diagram does not change. |
| `Scale` | On, Off | The circle, the cross, the boxes with their letters and the line of skin tones. |

#### Extended Settings

| Row | Values | What it sets |
| --- | --- | --- |
| `Waveform Lines` | Off, Zebra | Shows in the waveform [where Canon's zebra begins](#levels-of-the-zebra-in-the-waveform). Gray while `WFM Function` is Vectorscope. |
| `Trace and Lines` | | Opens the page below. |
| `Canon Histogram` | Hide with Scope, Show | Canon's own histogram, which would stand beside the diagram: away for as long as a diagram is over the picture, with the vectorscope too, or always there as Canon has it. |
| `False Color` | | Opens the page below, in a build with [false color](#false-color---false-color). |
| `Markers` | | Opens the page [Markers](#markers), in a build with [framing lines](#framing-lines-over-the-live-picture---marker-lines---marker-frame). |
| `Menu Color` | Cine Orange, Red, Magenta, Blue, Purple, Yellow, Green | The color of these pages: orange as on a Cinema EOS, or that of one of Canon's own tabs. The page on the screen keeps its color; the next tab you turn to has the new one, and so has the menu when you open it again. |
| `Reset Position` | | Only with [`--quick-row`](#quick-row---quick-row), and only when a finger has moved a diagram: SET puts both back to their side. |

#### Trace and Lines

| Row | Values | What it sets |
| --- | --- | --- |
| `Attack` | Normal, High, Max | How bright a place in the diagram is that only few points of the picture have. High and Max show small bright things that are hard to see otherwise; the rest of the trace stays as it is. |
| `Persistence` | Off, Short, Long | What the diagram showed fades over the next ones, instead of going at once. Short is gone after 8 diagrams at most, Long after 31 at most: the brighter it was, the longer it stays. |

#### False Color

The colors themselves come and go with Canon's menu item **Zebra**: it has to be on. This page says where they are then, and what they mean.

| Row | Values | What it sets |
| --- | --- | --- |
| `Show on` | Off, LCD, VF, LCD+VF | On which display [the colors](#false-color---false-color) are: none, the rear screen, the viewfinder or both. Until a value is chosen it is the one of the build. With Off the zebra has no colors of R Mod's, and the rows below are gray. |
| `Levels` | Auto, Standard, Canon Log 3, HDR PQ | For [which kind of picture](#levels-of-the-false-color) the colors are. |
| `Color Key` | On, Off | The [key to the colors](#key-to-the-colors---false-color-key), in a build that has it. |

#### Levels of the false color

**Levels:** middle gray and white lie at other places in a Canon Log 3 picture than in one of standard video, so each kind of picture has its own levels for the six colors. **Auto** takes those of the picture on the display, and is right for nearly every movie. The other values always take the same ones. That helps when the picture you look at is of another kind than the one you think in, for example with View Assist, or when you want to compare two cameras. When it does not fit the picture, the colors do not mean what the table of the colors says.

The levels of Canon Log 3 come from Canon's published curve, those of HDR PQ from the standard SMPTE ST 2084, with white where the picture itself ends when it has that curve. Standard is a choice of ours that was not compared with a gray card. Host tests only: no camera has shown this page yet.

#### Markers

Lines and frames over the live picture that help you compose, never in the photo or the movie ([user guide](../src/experimental/video_tools/docs/user-guide.md#10-markers)). The lines of the build are there at the start; everything else is Off. A line is yellow, blue, green, red, black, gray or white.

| Row | Values | What it sets |
| --- | --- | --- |
| `Show on` | Off, LCD, VF, **LCD+VF** | On which display the lines are. |
| `Center Marker` | Off, a color | The middle of the picture. SET opens a page with `Color` and `Type`: a cross, a cross that is open in the middle so that you see what is there, a small dot, a larger dot. |
| `Horizontal Marker`, `Vertical Marker` | Off, a color | A level or an upright line through the middle, for a horizon or a wall. |
| `Grid Marker` | Off, a color | Two upright and two level lines at the thirds. |
| `Frames and Masks` | | Opens the page for the [part that you keep](#frames-and-masks). |
| `User Markers` | | Opens the page with your [own frames](#user-markers). |

#### Frames and masks

What another format would show of the picture, for example a 2.39:1 film or a square post, and how much stays clear of its edges.

| Row | Values | What it sets |
| --- | --- | --- |
| `Aspect Marker` | Off, a color, Mask 100%, 75%, 50%, 25% | Two lines at the edges of the part with the chosen ratio, or a mask that darkens what lies outside it. 100% is black. |
| `Marker Aspect Ratio` | 4:3, 13:9, 14:9, 16:9, 1.375:1, 1.66:1, 1.75:1, 1.85:1, 1.90:1, 2.35:1, 2.39:1, 9:16, 4:5, 2:1, 1:1, Custom | Width to height of that part. When the picture has this ratio already, nothing is drawn. |
| `Custom Ratio W`, `Custom Ratio H` | 0.01 to 9.99 | The two numbers of the ratio Custom. Gray with the others. |
| `Safe Area Marker` | Off, a color, a mask | A frame inside the edges, for titles and for screens that cut the edge off. |
| `Safe Area Basis` | Whole Picture, Aspect Marker | What the safe area is a part of. While the aspect marker is Off it is always the whole picture. |
| `Marker Safe Area %` | 80, 88, 90, 93, **95** of Side; 80, 90, 92.5, 95 of Area | How much of it lies inside: of its width and height each, or of its area. |

A list with more than eight values does not fit on the screen, so SET opens a page with six of them. `Selected` stands beside the one in use, `More values` goes on to the next ones and from the last to the first, SET on a value takes it and goes back, and MENU goes back without a change.

#### User markers

Three frames of your own, for example for the place of a logo or two formats at once. Each has a page with its `Color` and these choices:

| Row | Values | What it sets |
| --- | --- | --- |
| `Size`, then `Size Method` | Pixel; Ref. Area & Ratio; Ref. Area & Magn. | How the size is given: by `Width` (2 to 2048) and `Height` (2 to 1080); as the largest part of an area with a ratio; or as `Magnification (%)` of an area, 50 to 150. |
| `Position`, then `Position Method` | Center Coordinates; Upper-left Coordinates; Center on Marker 1 or 2 | Where it stands. Center counts from the middle, `Horizontal` -1024 to 1024 to the right and `Vertical` -540 to 540 upwards. Upper-left counts from the corner, 0 to 2048 to the right and 0 to 1080 down. Or it has the same middle as a marker with a smaller number. |
| `Reference Area` | Whole Picture, User Marker 1, User Marker 2 | The area for the last two size methods. A marker can only take one with a smaller number, and that one may be Off. |
| `Aspect Ratio`, `Custom Ratio W`, `Custom Ratio H` | as on the page before | The ratio for Ref. Area & Ratio. |

The numbers are points of a picture that is always 1080 high, and 2048 wide in 17:9, 1920 in 16:9, 1620 in 3:2, 1440 in 4:3 and 1080 in 1:1. So a frame stays on the same part of the picture on both displays and in each movie size. Widths and heights are even numbers.

A number is typed on the same kind of page as the [line of the picture](#one-line-of-the-picture). Its range stands at the top. Going down below 0 gives a minus sign, and a ratio has its point before the last two digits.

All pages of the markers have run in host tests only: how they look, a page above five others, and the shades of the masks were not seen on a camera yet.

#### Spot of the picture

**Spot:** shows how bright, or which color, one thing in the scene is, for example a face or a gray card. The waveform unit counts a square in the middle of the live picture, about a tenth of its width, a second time, and the diagram shows this part in red over the trace of the whole picture. An orange square in the live picture shows where it is, on the display that has the diagram. The unit does the counting, so a spot costs the processor nothing; Canon's own code draws the square on the layer of the AF frames, so it is never in the movie. The lines and numbers of the diagram have the color of the trace then, because the unit and the display have one second color, and the spot takes it. The red trace does not fade with `Persistence`. Off at the start, and not seen on a camera yet.

#### Levels of the zebra in the waveform

**Waveform Lines, Zebra:** the zebra shows which parts of the picture are too bright, the waveform how much of the picture is near that level. With this row the waveform has a whole line at each level of the zebra, with the name `Z1` or `Z2` at its right end, so both speak of the same brightness, and you see how much room is left before the stripes come. RGB has the lines over all three parts, YPbPr over the brightness only.

The levels are those of Canon's menu item Zebra, **Zebra 1 level** and **Zebra 2 level**, and only for the pattern that is chosen there. They are read again for each diagram, so a change in Canon's menu is seen at once. It does not matter whether the zebra itself is on: the line is there without the stripes. A level that Canon's menu cannot have gives no line. `Scale` does not switch these lines. The place of Canon's settings was found by analysis of the firmware and has not been read on a camera yet, so compare the lines with the stripes at the first use.

#### Brightness in nits

**Vertical Scale for HDR, PQ/HLG:** a movie in HDR PQ stores real brightness, so the waveform can say how many nits (cd/m²) a part of the picture will have on an HDR screen, for example that a face stays near 100 and a lamp below 1000. The lines stand at 0, 10, 100, 1000 and 10000 nits, with `Gain` 2x at 0, 1, 5, 20, 100, 400, 1000, 4000 and 10000, and with 4x at 1, 2, 5, 10, 20, 50 and so on. Their places come from the published standard SMPTE ST 2084, where the full signal is 10,000 nits. With `YPbPr` only the brightness has these lines; the two colors keep the line of no color in the middle.

The scale changes the lines only, not the trace. It counts only while the camera shows an HDR PQ picture; with every other picture the lines show percent, as with `IRE`. The name of the value has HLG in it like that of Canon's cinema cameras, but an HLG picture has not been seen on this camera, so there are no lines for it. Host tests only: nobody has compared the lines with a known brightness yet.

#### One line of the picture

**Select Line:** shows the brightness along one line of the picture only, for example across a face or along a wall that should be lit evenly. An orange line in the live picture shows where it is, on the display that has the diagram. The number counts from the top: 0 to 1079 for a Full HD movie, 0 to 719 for HD, and only even numbers up to 2158 for 4K and 4318 for 8K. Until one is chosen it is the middle.

The page for the number has four digits and the buttons OK and Cancel. Up, down and the dials change the digit in the frame, left and right move the frame, SET goes on to the next digit and presses a button. With a finger: a digit, the arrows above and below it, the buttons. Only OK keeps the number. When you choose another movie size, the line stays in the same place of the picture and its number changes. The unit counts this line alone, so this costs the processor nothing, and Canon's own code draws the orange line, never into the movie. The page has run in host tests only: how it looks, a finger on it, and an arrow that is held were not seen on a camera yet.

#### How the pages behave

The first value of each row counts until another is chosen, except `WFM: VF`, `Show on` and the rows of the markers, whose start values are **bold** or come from the build. A change is seen when the menu is closed. In the viewfinder Canon's INFO button does not hide the diagram.

- **Software only:** Canon's own code draws the pages and moves through them. R Mod gives it the rows and hears what was chosen. The diagram itself is made by the camera's waveform unit, and the display adds size and opacity.
- **`Attack` and `Persistence` are work of the processor,** which goes through each new diagram once, because the waveform unit can do neither. With Normal and Off, as an image starts, it does not touch the trace. With `Max` and `Long` this took 9.4 ms for a diagram on average and 12.4 ms at most, measured on an EOS R5 with `2.2.1` in Full HD; the average and the longest time stand in the state of `scopes_trace.c`. The lines and numbers leave no shadow.
- **Canon's histogram comes back by itself** 0.2 seconds after the diagram has gone, and after three seconds when a diagram was expected and none came. R Mod calls the function with which Canon hides and shows it itself, and changes nothing in Canon's settings: which histogram it is, its size and the pages of the INFO button on which it stands stay as you chose them. After Canon's menu it can be seen for a moment.
- **The settings are kept** after power off, in two files on the SD card, `RMODTOOL.CFG` and `RMODTOO2.CFG`. Both have the same content. They are written one after the other, when the page or the quick row closes, or two seconds after the last change while it stays open, and never while a clip is recorded or a photo is saved, so when the power goes in the middle of it, one of them is still whole. A file that is there but cannot be read is asked for again for up to half a minute, and as long as neither of the two can be read, nothing is written over them. The rules for a card that cannot be written are those of `--scopes`. A build without these pages knows only the first file, and a copy of it that these pages do not read, and finds the diagram and the lines there as they were chosen last; what is chosen in such a build goes over the settings here.
- **Room for the shutter count:** Manual/software URL and Certification Logo Display stay Canon's entries, so `--shutter-count` fits into the same build.
- **Canon's page behind Battery info. cannot be opened** while R Mod runs. It shows the health of the battery. Without the card it is back.
- When Canon's page from which the forms are copied in the camera is not as expected, the entry stays Canon's, with its own name and its own page, and R Mod looks again once a second.
- The pages are English in every language of the camera.
- Not with the XPan crop, and not with custom sounds.

**Evidence boundary:** on an EOS R5 with `2.2.1` the pages opened, values were chosen there, and the diagram was seen over the live picture in both sizes, without gaps: on the rear screen it begins 4 points after a multiple of 16, because at other places a diagram in size `Normal` had narrow vertical gaps. `Fullscreen` was used by a person as well. The line with both names, the page `Trace and Lines`, `Canon Histogram` and the diagram in the viewfinder have run in host tests only. An automatic test changed the tab with both dials and chose each value of the row `Menu Color`; the colors stayed when the tab changed. [Test results](../src/experimental/video_tools/docs/tested.md).

### Quick row (`--quick-row`)

Sets the diagrams while you film, without the menu, and lets a finger move them ([user guide](../src/experimental/video_tools/docs/user-guide.md#15-quick-row)). An option of [`extras`](#extras-without-xpan---profile-extras), off by default, for firmware [`1.8.1` or newer](#firmware-versions). It needs the [pages in the menu](#page-for-the-video-tools---video-menu):

```sh
python3 tools/build.py --profile extras \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --firmware 2.2.1 --scopes on --video-menu on --quick-row on \
  --output build/r5-video-tools-quick
```

#### Opening and closing the row

- **On the rear screen** a button with a small histogram stands in the lowest line of the live picture in movie mode, between Canon's fields for exposure and ISO. A tap on it opens the row; then an X stands there, and a tap on that closes the row. All buttons look like Canon's own touch icons: half transparent, and the chosen ones in Canon's color. Where the diagram can lie under the row, for example with the larger sizes, the row has a black ground.
- **In the viewfinder** hold the depth-of-field button for a second: the row opens, and closes the same way or by itself after 8 seconds without a key. Turn a dial or push the joystick to go from button to button; the one in Canon's color is chosen, and SET or a press on the joystick presses it. A yellow bar under a button means that it is on. On the rear screen the button opens the row too, and the color means on. What the button does otherwise, it still does.
- **Another button:** the row `Quick Row Button` on the page `Button and Touch`, which the page `Extended Settings` opens, has `DOF button`, as at the start, `SET button` and `Magnify button`. With one of the last two, a hold of that button for a second opens and closes the row. Over the live picture of a movie Canon then gets a short press of it at the release, no longer at the press, so Magnify magnifies when you let go; everywhere else, over HDMI and in photo mode the button is Canon's as before. In the row for the number of a line in the viewfinder a held SET moves the line, so there `Back` comes first.
- **A hint in the viewfinder** says which button it is: a second after you look into it, for three seconds, at the first five looks after the camera starts, never while you record. Once you have opened the row in the viewfinder it is off for good; the row `Viewfinder Hint` on the page `Button and Touch` switches it on again.

#### Buttons of the row

| Button | What it does |
| --- | --- |
| `WFM Off` | No diagram on this display. Which one it was stays chosen. |
| `Waveform`, `Vectorscope` | Shows the waveform or the vectorscope. Pressed again it opens a row of its own: `Line`, `Line +Spot`, `Select Line`, `RGB`, `YPbPr` for the waveform; `Normal`, `Spot` and `Lines` on and off for the vectorscope; `Gain` for both; `Back` to the first row. |
| `Select Line` | In the row of the waveform. Shows one line of the picture; pressed again it opens the row for the number of the line: `Up 10`, `Up 1`, `Down 1`, `Down 10` move it, and `Line` shows the number and puts it in the middle. Up is a smaller number, as the lines count from the top; from 4K on `Up 1` and `Down 1` go two lines, because there are only even ones. A button that is held, by a finger or with SET, goes on by itself after half a second. The orange line follows at each step, the diagram a moment later. While SET is held the number on the button stays; it is right again at the release. |
| `Histogram` | The [histogram](#histogram-as-a-diagram---histogram), in a build that has it. In the viewfinder it stands in the row of `Vectorscope`, which has no `Menu` then. |
| `CIE` | The [CIE diagram](#cie-diagram---cie-diagram), in a build that has it. The button then says `Measuring`, and `Measure again` when the diagram is there: a press measures anew. In the viewfinder it stands in the row of `Vectorscope` too. |
| `Marks` | The [framing lines](#markers) on and off, on the display where the row stands, in a build that has them. |
| `Place Locked`, `Place Free` | Only on the rear screen. Free: a finger on the diagram moves it, also while you record; a tap on it does nothing then. It is locked again when the row closes. |
| `< Left`, `Right >` | The other side. A diagram that was moved goes back to that side. |
| `Size` | The next size of the diagram: Normal, 2x, `Fullscreen`. Not there for the vectorscope with Gain 4x, which has the size Normal only. |
| `Gain` | In the row of each diagram. Its next gain: 1x, 2x, 4x; for a vectorscope with a larger size 1x and 2x. The size stays as it is. |
| `Menu` | Opens Canon's menu and in it the page of the video tools. While you record, Canon opens no menu; then the same pages come as [a panel over the picture](#the-settings-while-you-record). |

#### The settings while you record

Canon opens no menu during a clip. So the button `Menu` of the row then opens the pages of the video tools as a panel over the live picture: the same pages, rows and values as in the menu, in the same order. The panel is never in your recording.

- **On the rear screen** tap a row. A setting with up to three values goes to its next value; a longer list opens, with a yellow mark at the value of now. `Back` goes back, `Up` and `Dn` turn a longer page, and the X closes the panel. Canon keeps all its keys and dials, and every touch beside the panel.
- **In the viewfinder** a dial or the joystick goes from line to line, also up and down, and SET or a press on the joystick chooses. Above the first line stands `Back`, or the X on the first page.
- **The panel stands on the side without the diagram** and stays there until it closes. Where the diagram can lie under it, and always in the viewfinder, it has a black ground.
- **A grey row** says for two seconds why it has no effect now. `Select Line` closes the panel and opens the row for the number of the line.
- **It closes by itself** after 8 seconds without a touch or a key, half a second after the live picture of a movie went away, for example in photo mode or on the other display, and with the button that opens the row. Then all keys and touches are Canon's again. When the clip ends it stays until one of these.
- In the short moment in which a clip begins or ends nothing can be chosen.

#### Settings, moved diagrams and touch

- **Each button changes a setting of the pages in the menu,** so both always show the same, and all of it is kept after power off.
- **A moved diagram** stays inside the picture and keeps its place after power off, one place for waveform and parade and one for the vectorscope. The row `Reset Position` on the page `Extended Settings` puts both back; it is there only when one was moved. Fullscreen has one place, so there the buttons for place and side are away. In the viewfinder the diagram always stands at the side.
- **A tap on the diagram** on the rear screen can change its size, without the row, also while you record. Choose it in the row `Tap on Scope` on the page `Button and Touch`, which the page `Extended Settings` opens: `Off` at the start, `2x` for Normal and 2x in turn, `2x and Fullscreen` for all three. A tap also ends a `Fullscreen` that was chosen in the menu. The vectorscope with Gain 4x has one size, so a tap changes nothing there. On a free diagram a finger either moves it or taps, never both: the way decides, about a hundredth of the width of the screen. Only the part of the diagram between Canon's own touch buttons takes the tap, so these buttons work as before; Canon's touch focus does not work on that part while `Tap on Scope` is on.
- **A finger that goes down on a button** or on a free diagram never reaches Canon, so no focus point moves. Every other touch is Canon's as before. One exception: when a finger's release is lost, or a finger rests while two others come and go, up to two touches can go the wrong way. A finger that slides off, a second finger, or more than a second is no tap.
- The row is away in the menus, in Quick Control, in playback, on the page of the INFO button without displays, and when the camera is not in movie mode. After half a second there it has closed.
- Together with `--screenshot` both use the same place in Canon's code; the build takes care of it.
- **Software only:** Canon's own window system draws the buttons, as it draws its histogram. The buttons are never in your recording.
- The words are English in every language of the camera.

**Evidence boundary:** the row worked on an EOS R5 with `2.2.1`, with the buttons in Canon's look. The row for the number of the line, the tap on the diagram and the hint have run in host tests only. SET as the button and the joystick passed an automatic test on a camera, Magnify as the button a later one, with a short press and a long one. [Test results](../src/experimental/video_tools/docs/tested.md).

### Histogram as a diagram (`--histogram`)

Shows how many points of the picture are dark and how many are bright, as Canon's histogram does, but larger, in the viewfinder too, and where you want it ([user guide](../src/experimental/video_tools/docs/user-guide.md#6-histogram)). An option of [`extras`](#extras-without-xpan---profile-extras), off by default, for firmware [`1.8.1` or newer](#firmware-versions). It needs the [pages in the menu](#page-for-the-video-tools---video-menu):

```sh
python3 tools/build.py --profile extras \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --firmware 2.2.1 --scopes on --video-menu on --quick-row on --histogram on \
  --output build/r5-video-tools-histogram
```

- **To choose it:** `Histogram` in the row `WFM Function` of the menu, or the button `Histogram` of the [quick row](#quick-row---quick-row). It takes the place of the waveform or the vectorscope.
- **Brightness or colors:** Canon's own setting `Histogram disp` says it. Brightness is one gray diagram, dark at the left; RGB is red, green and blue side by side, each from dark to bright.
- **How high:** a column is full when one of the 256 levels has 1/32 of all points of the picture. So a plain wall is cut at the top, and small parts can be seen.
- **Size, place and opacity** are those of the waveform: `Size`, `Position` and `Scale` on the page `Waveform Settings`, the buttons of the quick row, and a finger. `Gain`, `Y Position`, `Select Line`, `Attack` and `Persistence` do nothing for it and are gray, and the quick row has no `Gain` while it is chosen.
- **The processor makes it,** not the waveform unit, which rests meanwhile. It reads the numbers that Canon counts for its own histogram, whether that one is on the screen or not, and draws in small parts, so that keys and live picture stay quick. At most 12 diagrams come in a second, fewer than the waveform has.
- When Canon counts nothing for half a second, the diagram goes, and it comes back by itself with the next numbers.
- **Never in your recording,** and in movie mode only, as the other diagrams.

**Evidence boundary:** on an EOS R5 with `2.2.1` an automatic test showed it in five movie modes, among them 8K MP4 and 4K at 120p; with Canon Log 3 and HDR PQ in standby only. A later test showed it while recording in 4K at 120p too. [Test results](../src/experimental/video_tools/docs/tested.md).

### CIE diagram (`--cie-diagram`)

Shows which colors the picture has, so you see before you record or grade whether a color is more than a screen can show ([user guide](../src/experimental/video_tools/docs/user-guide.md#7-cie-diagram)). The diagram is the CIE 1931 chart: the horseshoe holds all colors that the eye sees, and the two triangles in it are BT.709 (usual screens) and BT.2020 (HDR). A light point is a color of your picture; one outside a triangle cannot be shown there as it is. An option of [`extras`](#extras-without-xpan---profile-extras), off by default, for firmware [`1.8.1` or newer](#firmware-versions). It needs the [pages in the menu](#page-for-the-video-tools---video-menu):

```sh
python3 tools/build.py --profile extras \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --firmware 2.2.1 --scopes on --video-menu on --quick-row on --cie-diagram on \
  --output build/r5-video-tools-cie
```

- **To choose it:** `CIE Diagram` in the row `WFM Function` of the menu, or the button `CIE` of the [quick row](#quick-row---quick-row).
- **One measurement, not a running diagram.** The processor looks at the picture point by point, and that takes too long for each picture. So it measures once, which takes a moment, and then the diagram stands. Hold the camera still for it: a picture that moves is measured from several pictures.
- **To measure again:** press `CIE` in the quick row once more, or leave the page in the menu. It also measures by itself after another movie mode, another gamma or another display.
- **Colors as they are recorded:** in Canon Log and HDR PQ the light is worked out from the curve first. In HLG there is no diagram. Points that are nearly black are left out, because they have no color that can be told.
- **Size, place and opacity** are those of the vectorscope: `Size` and `Position`, the buttons of the quick row, and a finger. `Scale` on the page `Vectorscope Settings` switches the horseshoe and the triangles. `Gain`, `Attack` and `Persistence` do nothing for it and are gray. A larger size that you choose for it leaves the vectorscope's Gain 4x as it is: with that gain the vectorscope has the size Normal.
- **Keys and live picture stay quick:** the work is done in portions of at most 8 milliseconds, 4 while you record, and the waveform unit rests meanwhile.
- When the picture cannot be read, the diagram stays away and the next try comes after 5 seconds, for as long as it is chosen.
- **Never in your recording,** and in movie mode only, as the other diagrams.

**Evidence boundary:** on an EOS R5 with `2.2.1` an automatic test measured it on the rear screen in Full HD and in 8K MP4: about 0.6 seconds in standby and 1.0 while recording. With Canon Log 3 and HDR PQ it was measured in standby only. In 4K at 120p no measurement was finished; after a repair it took 1.6 seconds in standby and 4.4 while recording. The viewfinder was not checked, and the colors were not compared with a reference. [Test results](../src/experimental/video_tools/docs/tested.md).

### Diagrams in playback (`--playback-scopes`)

Shows the diagram that you have chosen over a photo or a clip in playback too, so you can check the exposure and the colors of what you have already recorded ([user guide](../src/experimental/video_tools/docs/user-guide.md#12-diagrams-in-playback)). An option of [`extras`](#extras-without-xpan---profile-extras), off by default, for firmware [`1.8.1` or newer](#firmware-versions). It needs the [pages in the menu](#page-for-the-video-tools---video-menu):

```sh
python3 tools/build.py --profile extras \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --firmware 2.2.1 --scopes on --video-menu on --quick-row on --playback-scopes on \
  --output build/r5-video-tools-playback
```

- **All diagrams:** waveform, RGB parade, YPbPr and vectorscope, and the [histogram](#histogram-as-a-diagram---histogram) and the [CIE diagram](#cie-diagram---cie-diagram) when the build has them.
- **The settings are those of the live view:** type, size, side, gain, scale, opacity and attack. `WFM: LCD` and `WFM: VF` switch the diagram on each display, and with this option they can be set in photo mode too. There is no quick row in playback: choose in the menu.
- **The processor counts the image,** because the camera's waveform hardware works for the live picture only. It does so once for each image, in portions of at most 8 milliseconds, so the keys stay quick; a moment after the image the diagram is there. With the next image the old diagram goes at once.
- **Over a clip** the diagram stands when the clip is opened or paused, not while it runs.
- **Away** in the index, while the image is enlarged, under a dialog, over HDMI in 4K, and on the INFO page with Canon's histogram. So INFO also gives you the image alone.
- **What is shown is counted:** the image as Canon has drawn it for the display, without its black sides, not the raw data of a RAW photo.
- **`Spot` and `Select Line` count the whole image here,** because nothing on the image could show which part of it they count. They are kept for the live view. `Persistence` does nothing, because nothing moves.
- When an image cannot be read, the diagram stays away. The next image is tried at once, and the same one again and again for as long as it is there.
- **Nothing in your photos and clips is changed.**

**Evidence boundary:** on an EOS R5 with `2.2.1` an automatic test showed all five diagrams over the start image of a clip, there after 0.4 to 0.9 seconds, and a new one with the next image. A later test showed them over a photo, and the waveform and the CIE diagram over a paused clip. The viewfinder was not tested. [Test results](../src/experimental/video_tools/docs/tested.md).

### Diagrams in 8K MP4 and fast 4K (`--scopes-fast-modes`)

Shows the waveform, the RGB parade and the vectorscope in 8K MP4 and in 4K at 100p and 120p too, in standby and while you record. Without it these modes have no diagram. An option of [`extras`](#extras-without-xpan---profile-extras), off by default. It can be built for the same [firmware versions](#firmware-versions) as the other video tools, `1.8.1` and newer. It has run on a camera with `2.2.1`; for the others it is prepared, not run on a camera yet. It needs the [pages in the menu](#page-for-the-video-tools---video-menu):

```sh
python3 tools/build.py --profile extras \
  --toolchain /path/to/arm-none-eabi-15.2.1/bin \
  --firmware 2.2.1 --scopes on --video-menu on --scopes-fast-modes on \
  --output build/r5-video-tools-fast
```

There is nothing to set for it: the diagram comes by itself in these modes, with the choices of the pages in the menu and of the [quick row](#quick-row---quick-row). In all other movie modes everything stays as it is without the option.

#### What is different from the other movie modes

- **It moves in small steps.** A new diagram comes about twelve times a second, not with each picture.
- **It is a little coarser.** What is counted is Canon's small live picture with 640 x 360 points (640 x 338 in the 17:9 modes), in 256 columns. When that takes the camera too long, there are 160 columns until the next live view.
- **`Select Line`** takes the line of the small picture that lies nearest to yours. So neighboring numbers can show the same trace.
- **It can pause.** When Canon needs one of the parts, for example at the start of a clip, the diagram of before stays for a second and then goes away. It comes back by itself, after three seconds at the latest when the parts are free again.
- **Not in HDR movies** in these modes, because Canon uses one of the parts there.

#### How it works

- **Works with Canon's hardware.** In these modes the live view runs through a path with two outputs that never reaches the waveform unit. So R Mod borrows memory from Canon, copies one small live picture into it with the camera's copy engine, and lets a memory reader, the counter of the waveform unit and a writer make the diagram of it. These parts are free in these modes. The processor adds only the red trace of a spot and the trace of a single line, and spreads the columns to the usual size.
- **The recording and the live view come first.** Before each count, and again between its steps, R Mod reads about a hundred words of Canon's and of the hardware. When one of them says that a part is needed, nothing is started, or the count gives everything back at once.
- **What can get lost comes back by itself.** A part that never says that it is ready, or says it too late, ends the count after some milliseconds; it is given back at one of the next steps, and only then a new count begins. After five counts in a row that were refused there is a pause of three seconds.
- **One thing does not:** a memory reader that neither finishes a picture nor confirms that it has stopped. It may still be at work, so R Mod does not touch it again. The borrowed memory goes back to Canon, and the diagrams of all other movie modes go on as usual, because they do not use this reader. In 8K MP4 and fast 4K there is no diagram until the camera has been switched off and on: after three seconds the rows `WFM: LCD` and `WFM: VF` are gray there and say `Switch the camera off and on to use this function.` The histogram and the CIE diagram can still be chosen there. In an image with `--playback-scopes` the two rows stay free and say nothing, because they also switch the diagram in playback. This was made to happen in host tests; whether it can happen in a camera is not known.
- **The parts have power only while they are needed.** R Mod enters itself as a user of the parts before it reads or writes the first of their registers, and takes itself out after the last one. It does so only while the live view is open, so in playback and in the menu nothing is switched on. When the camera is switched off in the middle of a count, the count is still closed in the usual way.
- For developers: Canon's log gets the reason of a pause in the row `R5SC` ([meaning](addresses.md#18-diagrams-in-8k-mp4-and-fast-4k-opt-in---scopes-fast-modes)).

**Evidence boundary:** on an EOS R5 with `2.2.1` an automatic test showed the three diagrams in 8K MP4 and in 4K at 120p, in standby and in clips of 15 seconds, with 9 to 12 new ones a second. Signals of the hardware that are lost, late or repeated were tried in host tests only. 4K at 100p was not run, and no other firmware. For the firmwares from `2.2.0` down to `1.8.1` one more thing is only likely, not proven: how many users Canon's live view has for each of the parts. If a version has fewer than R Mod expects, each count is refused there and these modes have no diagram. Canon's histogram can then be away for up to three seconds, because it makes room for a diagram that does not come (`Canon Histogram` on `Hide with Scope`, the default); after that it comes back by itself. If a version has more, this one check lets a count begin too easily; all other checks before and during a count still apply. [Test results](../src/experimental/video_tools/docs/tested.md).

---

## 7. Disclaimer, Known Limits, and Recovery

- **Experimental software**: Limited functional photo testing on an original EOS R5 `2.2.1` with `16 GB` FAT32 SDHC and full-capacity `128 GB` exFAT SDXC cards has been reported (`build36`, user-confirmed XP startup + Mambo shutter; returned logs from that `build36` run have not been inspected; prior `build29` logs verified release counter `113072 -> 113073 -> 113074` across two new CR3 frames). The public source-repackaged rebuild has not itself been hardware-tested.
- **Risks**: Running resident firmware code may cause camera hangs, Canon assertions (`ERR70` or similar), lost or corrupted card data, or require recovery.
- **No warranty / no Canon affiliation**: Provided under `GPL-2.0-or-later` with zero warranty and no affiliation with or endorsement by Canon Inc.
- **Persistent flag & no uninstaller**: `BootDisk` remains set in camera NVRAM across card formats and card removal. This repository provides no flash/NVRAM writer and no guaranteed safe installer or uninstaller.
- **Observed recovery**: On the reference R5 `2.2.1` body, removing the experimental SD card and power-cycling without it restored normal camera operation (user-confirmed). Treat that as an observation on that camera, **not** a brick-proof guarantee.
- **Unverified areas**:
  - **Burst shooting, movie recording, blocked shots, card errors, shutdown margin, and an immediate user mute control** are **unverified**.
  - **Physical audio latency is unmeasured**: Never cite the worker's `20 ms` polling interval as a measured shutter-to-speaker physical latency.
