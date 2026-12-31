# How it works

A technical overview for developers. All addresses belong to the original Canon EOS R5 on firmware `2.2.1`; for other versions see [Boot flow at a glance](#boot-flow-at-a-glance). The plain-language version is in [getting-started.md](getting-started.md#how-it-works).

## Boot flow at a glance

```mermaid
flowchart TD
    A["Camera on, card with autoexec.bin"] --> B{"Start part of the program file whole?"}
    B -->|no| X["Camera stops, screen stays dark"]
    B -->|yes| C{"Rest of the program file whole?"}
    C -->|no| S1["S1 Program file is damaged"]
    C -->|yes| D["Read the checksum of Canon's firmware"]
    D --> E{"Built for this camera and firmware?"}
    E -->|"yes, its addresses are in the program"| H{"Camera software as expected?"}
    E -->|no| F{"List of address tables behind the program whole?"}
    F -->|no| S179["S7 Address tables are missing<br/>S1 Program file is damaged<br/>S9 Table does not match"]
    F -->|yes| G{"Address table for this firmware and boot loader?"}
    G -->|"no, firmware unknown"| Q{"Model number of a supported camera?"}
    Q -->|"yes, or no number"| S2["S2 Firmware not supported"]
    Q -->|no| S10["S10 Camera not supported"]
    G -->|"no, boot loader unknown"| S3["S3 Boot loader not supported"]
    G -->|"checksums contradict each other"| S5
    G -->|yes| T{"This table whole?"}
    T -->|no| S6["S6 Its address table is damaged"]
    T -->|yes| P["Put its addresses into the loaded program"]
    P --> H
    H -->|no| S5["S5 System check failed"]
    H -->|yes| R["Copy R Mod into place, start Canon's firmware with R Mod"]
    S1 & S179 & S2 & S10 & S3 & S6 & S5 --> W{"Way back to Canon's firmware known?"}
    W -->|yes| M["Show the message for some seconds, then start Canon's firmware: nothing of R Mod runs"]
    W -->|no| N["Show the message, camera stops"]
```

- **Checksums decide, the model number only explains.** It is read when the checksums have already said no, and only chooses the words of the message. Today only the EOS R5 is supported.
- **All or nothing.** Everything is checked before the first address is changed, and Canon's code is compared before anything is copied into place.
- **The tables are in memory only during the start.** They lie in the loaded file, which Canon's firmware overwrites; nothing is looked up while the camera runs.
- The message needs display steps of the camera's own boot loader. If they are not there exactly as known, nothing is shown and the rest is the same.
- An image for one firmware (`--rom`, `--firmware 2.2.1`, `xpan-crop`) has no tables and shows no message: on any other firmware it goes straight to Canon's, and a damaged file stops the camera.

What the codes mean and what to do: [usage.md](usage.md#firmware-versions). The same start with addresses and file names, for an image for `2.2.1`:

## `shutter-feedback` Boot, Handoff, and Audio Flow

```mermaid
flowchart TD
    A["Camera BootDisk Flag Enabled + Native Card Markers"] -->|"Loads autoexec.bin to staging"| B["autoexec.bin Staging at 0x00800000"]
    B --> C["ML Image Check: Footer 0xE12FFF13 and Whole-Image 32-bit LE XOR == 0"]
    C -->|"Checks pass"| D["R5 2.2.1 ROM Guard at 0xE0100000: u32 Sum == 0x22C94093 over 65536 Words"]
    C -->|"Checks fail"| X["Guard Failure: WFI Park; Camera Startup May Hang"]
    D -->|"ROM mismatch"| Y["Another Firmware: Nothing of R Mod Runs, CamIF Programs Loaded Again, Core 0 Starts Canon at 0xE0100001 (canon_start.c)"]
    Y -->|"Boot loader not recognised"| X
    D -->|"Guard passed: secondary cores"| E["Secondary Cores Poll RAM Slot 0xDFFC4FA0 for 0xE0100001"]
    D -->|"Primary core, image built without a dump"| Z["Compare Canon's Regions with Their Checksums, Copy the Startup Block and the Other Pieces from ROM into the Loaded Image (startup_copy.c)"]
    Z -->|"Equal"| F
    Z -->|"Different"| Y
    D -->|"Guard passed: primary core"| F["Copy Resident to 0x001994B0 + BSS + 4096B Stack; Signal 0xDFFC4FA0"]
    F --> G["Patched Startup Copy + create_wrapper: CamIF 0xE0005B79 / 0xE000D077, Shrink UserPool >= 524304B Free, Call 0xE027DC79"]
    G --> H["init_wrapper Calls Original Canon Init Thumb 0xE010021F"]
    H --> I["Check Context CPSR/0x100C/0x102C; Play Startup WAV via SE_BeepStart Thumb 0xE08B1971"]
    I -->|"Poll 0xE07F14DB / Sleep 20ms 0xE07F1703; Skip B:/R5AUD001.TXT"| J["Register Diagnostic Observer: register_slave 0xE07F1FCB, ACK 0xE07F2575, DebugMsg 0xE080A2D5"]
    J -->|"Property 0x12000003 Diagnostic Only"| K["Create & Start Worker Task: create 0xE047E975 / start 0xE047EA9F (4096B Stack, Priority 19)"]
    K --> L["Worker Sleeps 20ms (0xE07F1703); context = [0x0001259C], count = [context + 0x1A14]"]
    L -->|"Positive Counter Delta in Same Context"| M["Play Shutter WAV via Same Stock API SE_BeepStart Thumb 0xE08B1971 (Busy/Coalesced Shots Drop)"]
```

## `xpan-crop` Drawing, File, and Playback Pipeline

For `--profile xpan-crop`, the primary/secondary boot handoff places resident code at `0x001994B0` and constructs a build-dependent private MMU `TTBR1` root (`22` 4 KiB pages, `40` code patches, `10` L2 tables, `143` witness pages; `23/41/10/145` with either record indicator option) and routes aspect `7` (`16:9` -> `XPan`, `512:189`) across property `0x80040054`, menu vector `0xE38F614C`, Q label `0xE0B5D22C`, live framing `0xE20CFC64`, JPEG/RAW crop (`0xE0CD98DA`, `0xE017B61C`, `0xE098FB2C`), playback Main/tags/cache (`0xE0334E4C`, `0xE03141E4`, `0xE07732BE`, `O+0x34==0`), `fit` (`0xE0710D04`), native `Trim` (`0xE078DE84`), `guide` (`0xE06CBFD6` -> bail `0xE06CC061`), and the automatic-review fix (authority `0xE054C530`, outline `0xE0A956FE`, review descriptor `0xE063FBEE`). The opt-in record indicator adds one counter-only hook at `GUI_SetRecordingState` (`0xE07C6FBC`) and a worker step that submits a generated start and/or stop cue through `SE_BeepStart`. See the complete diagram and invariants in **[xpan.md](xpan.md)** and typed table in **[addresses.md](addresses.md)**.

### `xpan-crop` built without a ROM dump

Without `--rom` the image holds nothing from Canon's ROM. In the loaded file, before anything is installed, `startup_from_camera` (`src/r5_221/startup_copy.c`) does this on core 0:

1. It compares every region that the builder would verify in a dump with its checksum from `config/region_checksums.json`: the base code regions, the `3` boot table slices, the `156` XPan pages, the `3` single functions that the shared hooks call, the regions of the chosen options, the framing table (`0xE20CFC64`, `3,360` bytes) and the menu symbol (`0xE38F614C`, `968` bytes). The three playback route words lie in page `0xE0711000`, which is one of them. The first difference ends it, and `canon_start` starts Canon's firmware.
2. It copies Canon's 4 KiB startup block into its empty place and puts R Mod's seven branches in.
3. It copies the other pieces into their empty places: the page at `0xE0100000` for the private page table, `168` bytes of the menu symbol (everything but the outlines and three length fields), and of each of the 12 framing rows the original row and the nine numbers of the projected row that stay as they are. `xpan_frame_row_cases` is linked two or three times (once in each object that includes the header), and each copy is filled.

Then the resident part is copied as in any build. `tools/no_dump.py` writes the table for these steps (`startup-facts.inc`) and refuses a piece that lies outside a compared region. An emulator with a real ROM showed the same resident bytes as a build with `--rom`. On 28 December 2026 one image with every option (`3527083124f3`) ran on the owner's R5: normal start, an XPan photo, record sounds, shutter count and a restart. RATE saved the screen files but no JPEG, as expected with RAW-only photos; the screenshot JPEG and an image that finds a difference have not run on a camera.
