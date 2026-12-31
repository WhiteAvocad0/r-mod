# Porting & Contribution Guide

This project supports the **original Canon EOS R5**, tested on firmware `2.2.1` only. Other versions of its firmware can be [added with one file](#2-another-firmware-version-of-the-eos-r5). All other camera models are **unsupported** and require independent, target-specific ports; [section 2](#newer-firmware-and-other-cameras) names the candidates.

> [!IMPORTANT]
> **Read-Only Recon First — Never Cross-Flash**
> Never invite users to test or cross-flash an EOS R5 `2.2.1` binary onto another camera model or firmware version, and never port addresses by guessing offsets from another ROM.

> [!NOTE]
> **Volunteer reports.** Owners of other cameras can choose their camera in R Mod Assistant's [test mode](gui.md#testing-on-another-camera), agree to test, and send a short report (no ROM, no ROM hash, no personal details) to the maintainer's report service ([`services/reports`](../services/reports/README.md)). Those reports show which cameras are waiting; they are not port evidence by themselves.

---

## 1. Required Target-Specific Evidence for a New Port

A valid port to a new firmware version or model (such as an R6-family camera) must provide independently verified, target-specific evidence for every layer below:

1. **ROM Provenance & Immutable Code Fingerprints**:
   - Acquired read-only ROM dump provenance (text digests / sanitized bounds only — never upload ROM or `.FIR` binaries).
   - Target-specific `FW_MAIN_START` additive word-sum guard (`FW_SIGNATURE` over `FW_SIGNATURE_WORDS`) and exact startup instruction bytes at every patch offset (`M['patches']`), allowing per-camera settings variance outside immutable code without bypassing code validation.
2. **Handoff, `UserPool`, Stack, and Cache Coherency**:
   - Verified `FW_AUTOEXEC_BASE` staging address, `FW_SECONDARY_SLOT` multi-core hold mailbox, and `FW_RESIDENT_BASE` / `FW_USER_START` / `FW_USER_LENGTH` / `FW_OBJECTS_START` / `FW_MINIMUM_USER_LEFT` pool bounds.
   - Verified `FW_CAMIF_FIXUP`, `FW_CAMIF_STATUS`, `FW_INIT_FACTORY`, `FW_CANON_INIT`, `FW_CACHE_CLEAN`, `FW_CACHE_INVALIDATE`, and `FW_BZERO` Thumb entry points and calling conventions.
   - Preserved Canon init-task stack for scheduling calls (`witness` / `audio_attempt` / `observer_start` / `sound_boot_start_worker`), limiting the private stack to early `CamIF` polling.
3. **Stock Audio Descriptors & Readiness Slots**:
   - Verified `SE_BeepStart` (`AUDIO_BEEP_START`), `AUDIO_STATE_QUERY`, `sleep_ms`, 64-byte descriptor layout (`OutSel`), 32-byte DMA alignment, and read-only readiness slots (`AUDIO_SINGLETON_SLOT`, `AudioCtrl`, `AudioIC`, output context, ICU cache kind/init, and `VAIF`/`AK` parameter slots).
4. **Release Counter & Positive-Delta Semantics**:
   - Verified `OBSERVER_COUNTER_CONTEXT_SLOT` + `counter_field_offset` from target disassembly.
   - Strict separation between **baseline initialization** and **capture advance**: initial reads, null/unobserved contexts, context-pointer changes, and counter resets (`val < baseline_val`) must **only** re-seed the baseline and must never trigger audio.
5. **Owned Raw Task IDs, Preemption Flags, and Cleanup**:
   - Verified non-asserting `create_task` / `start_task` / `delete_task` cores and failure sentinels (`raw_id == -1` failure check vs valid high-bit opaque `u32` handles).
   - Separate per-call `*_return_observed` flags so worker preemption inside `start_task` cannot be misread as an observed `-1` return.
   - Cleanup (`delete_task`) restricted strictly to failed `start_task` on a newly owned task; fault latching and non-blocking callback isolation (no audio submission, waiting, or FIO inside property-observer callbacks).
6. **State Cleanup & Busy Policy**:
   - Resetting shared audio observation state (`audio_state` words) on every playback attempt so startup state never leaks into shutter attempts.
   - Explicit busy/coalesced drop policy without queued delayed playback.

---

## 2. Another Firmware Version of the EOS R5

A version is **one new file**, `config/firmware/r5/VERSION.json`. No other file changes: the builder, the app and the tests look into the folder. A boot loader that no camera had before is one file in `config/boot_loader/r5`. Another camera gets folders of its own beside `r5` and a file in `config/camera` with Canon's number of the model, but needs its own port first ([below](#newer-firmware-and-other-cameras) and section 1).

| Key | Content |
| --- | --- |
| `firmware` | the version, as in the file name |
| `program_crc32` | CRC-32 of the first 256 KiB of Canon's program |
| `boot_loader` | the boot loader that this version brings, or `any` if it brings none, so that the camera keeps the one it has. `any` means each boot loader that has a file, not every one there is: with another one R Mod does not start (message S3), and the builder and the app say so. Which one a camera had from the factory is not known to us |
| `started_on_camera` | `true` only after R Mod has run on a camera with this version |
| `not_yet` | options of the builder that do not work there, each with the reason. A build with such an option leaves the version out. `scopes_fast_modes` is an exception: only this part is left out (`PARTS` in `tools/firmware_tables.py`), and numbers and regions that only it needs may be missing in the file |
| `numbers` | Canon's addresses and sizes by name, each with `number` and `what` it is; the names come from [`config/canon_names.tsv`](../config/canon_names.tsv). A name that is missing is left out only where no chosen option needs it |
| `code` | the regions of Canon's code that are compared at the start, by the names of [`config/region_checksums.json`](../config/region_checksums.json), which says for each what it is and why it is compared, its length and how the checksum is made (it is not a CRC-32). Every function that R Mod calls has to lie in one of them on every version; where a page of `2.2.1` does not hold it on another one, it is a small region of its own, such as `screenshot_semaphore_take`. A test looks for a called function without a region. A name such as `screenshot_page_e07e4000` gives the option that needs the region and its address in `2.2.1`; the address in this version stands in `address`. `checksum`: over that place |
| `more_code` | only where needed: more whole pages of 4096 bytes that are compared, because what stands in one page of `2.2.1` lies in several pages here. By the group of options that needs them, then by address; `beside` is the region of `code` that holds the rest. An image without these options does not compare them |
| `crc32` | checksum over all the others |
| `about`, `what`, `purpose` | texts for the reader, written by the tool; leave them out in a new file. A name that changes in `config/canon_names.tsv` or in a target contract has to be changed in these files by hand |

1. Find each function and variable in a dump of that version by its code, never by an offset from another version. Compare what it does and how it is called.
2. Write the file and run `python3 tools/firmware_tables.py config/firmware/r5/VERSION.json`, which writes the texts and the checksum and checks all files. Without a file name it renews the texts of all files, after a change of a name or purpose. `--check` only compares. With `--rom YOUR_DUMP` it makes the checksums of all regions from a dump of that version, and stops when the dump is of another version or Canon's bytes at a hook are not the expected ones; so write any checksum, such as `0x00000000`, into a new file and let the tool put in the right ones. The files of some updates bring no boot loader: the checksums of its regions then stay as they are in the file.
3. Build with `--firmware VERSION`. The build stops when a number is missing and names what is missing, when a hook does not fit there, or when the image with the table is not the same as one linked for that version.

**A new address in the sources** needs a name: add a line to `config/canon_names.tsv`, run `python3 tools/canon_names.py`, use `CANON_NAME`, and add the number to the version files. If R Mod calls it, it also has to lie in a compared region of the option that calls it ([target contracts](../config/xpan_target_contract.json), then `python3 tools/no_dump.py --rom YOUR_DUMP`). A build for several versions stops at a number that can be an address and has no name. It leaves out one whole file, `counted_cie.c`: that only calculates, and its tables come from published formulas, so no address of Canon can stand there. Keep it that way. It cannot notice a small number, below `0x1000`: a place inside an object of Canon's, the number of a dialog or a picture. Compare these in each version too, and give one a name of the kind `number` as soon as it differs in one of them, as `SETTING_MOVIE_SIZE` does in `1.8.1`.

**If you have an open branch** from before the names: rebase, then replace each address you added by a name as above. Addresses that were already there have their names in the table; `python3 tools/canon_names.py --check` and a build without `--rom` find what is left.

### Newer firmware and other cameras

**A newer firmware of the EOS R5:** until it has a file, R Mod does not run on it. An image for several versions says so on the screen and then starts Canon's firmware; an image for one version (`--rom`, `--firmware 2.2.1`, `xpan-crop`) starts it without a message. Both can do so only with the known hand-over steps of the boot loader: if these are not there exactly, the camera stops. Both known boot loaders have them; a camera that still has an older one from the factory may not. To support the version, its file is added, and one more file if it brings a new boot loader. The builder and the start code stay as they are, unless Canon has changed the functions, data or boot loader steps that R Mod uses.

**Other EOS R cameras:** the structure is prepared, the support is not. Numbers of other firmware versions and boot loaders stand apart from the code, in a folder for each camera model, and the builder uses only `r5`. The folder `r6` and `config/camera/r6.json` are a list of addresses of the EOS R6 for a port, with the field `status`: `addresses only, no support`; the builder stops at a file with this field. [How a port goes on from there, step by step](../src/experimental/video_tools/docs/porting-to-another-camera.md). The numbers of 2.2.1 are still in [`config/canon_names.tsv`](../config/canon_names.tsv) and in the target contracts. Candidates for ports are the cameras of the same processor generation (DIGIC X): EOS R3, R5 C, R6, R6 Mark II, R6 Mark III, R7, R8, R10, R50 and R50 V.

> [!WARNING]
> **None of these cameras is supported, and an image for the EOS R5 must never be used on them.** R Mod starts only when the checksums of Canon's code match a known firmware. On another model they do not match, so none of its features start.
>
> Returning to Canon's firmware depends on known steps of the boot loader too. Where these differ, R Mod stops, and the screen can stay dark, without a message, until the card or the battery is taken out. For the EOS R6 with boot loader 0.21 the way back is known since it was compared on a PC: Canon's firmware should start there without a message. The same start code has run in Magic Lantern on one EOS R6 with 1.9.0, in a build that expects another firmware on purpose, and Canon's firmware [started normally](https://github.com/simoneluconi/magiclantern-eosr/pull/24). R Mod itself has not run on an R6 and stays unsupported there.
>
> Each model needs a port of its own: its addresses, its boot loader steps, on some models also different start code, and tests on that camera.

### Which models have a waveform unit

The [diagrams of `--scopes`](usage.md#waveform-rgb-parade-and-vectorscope---scopes) are counted by a unit of the camera's processor, not by R Mod. A model without this unit cannot have them this way; there they would have to be counted by software. The table was read in the firmware of each model and **not tried on a camera**. It shows only where a port of the diagrams could make sense; `--scopes` works on the EOS R5 alone, with firmware 1.8.1 or newer.

| Waveform unit | Models |
| --- | --- |
| Driver found, like on the EOS R5 | R5 C, R3, R6, R6 Mark III |
| **Assumed missing:** Canon's functions for the unit are empty there and only report an error | R6 Mark II, R7, R8, R10, R50, R50 V |
| Not known | all others, among them R1 and R5 Mark II |

---

## 3. Contribution Boundaries

- **Do not upload** Canon ROM dumps, `.FIR` updates, private/copyrighted audio clips (such as Windows XP or Mambo), personal photos (`.CR3` / `.JPG`), or raw SD card images.
- **Allowed in issues and PRs**: Source changes, host unit tests (running without private lab paths or copyrighted assets), sanitized memory bounds, and text SHA-256 digests (`build.json` / `source_manifest_sha256` / ROM digest text).
- **No automatic binary releases**: Do not add CI workflows that build or publish `autoexec.bin` releases or embed Canon bytes.
- **No compatibility promises**: Filing a port request does not promise that a model or firmware version is compatible or will be supported.

---

## 4. Opening the App's Camera Steps to Other Cameras

R Mod Assistant's *Copy camera firmware* (`ROM`) and *Enable card startup* (`BOOTDISK`) steps each have a switch in `OTHER_CAMERA_READY` (`tools/gui/wizard.py`). Both switches are currently open in test mode behind the honest consent warning and a **Skip this step** button, with the following safeguards and limits:

1. **Separate R5 `2.2.1` guarded scripts vs. address-free test-mode scripts (`tools/cardprep/cbasic.py`):** On EOS R5 `2.2.1` (`SCRIPTS`), the BootDisk enable and disable scripts check the 256 KiB firmware signature at `0xE0100000` (`0x10000` words summing to `0x22C94093`, matching `config/target_contract.json`) before changing anything, write `B:/BOOTFLAG.TXT` with the found/expected values and result, and read back BootInfo (`0xE3FF8000` `+0x00`, `+0x04`, `+0x0C`, `+0x24`) so confirmation requires no 64 MiB ROM dump (pattern adapted from `simoneluconi/magiclantern-eosr` and `lclevy/cbasic_examples`; both new scripts and `DisableBootDisk()` remain **hardware-untested** until run on an R5). In test mode (`UNTESTED_SCRIPTS`), all scripts remain address-free and never dereference `*0xE0100000` or hardcode `B:/`, because non-R5 ROM base addresses and card-slot letters (`A:/` vs `B:/` on single-slot bodies) are unverified and reading an unmapped address could fault. They call only Canon's named event procedures (`SaveAllRomImageToFile()`, `EnableBootDisk()`, `DisableBootDisk()`). `DUMP_SCRIPT` makes no flash/NVRAM write calls. On an untested camera, exact camera-side behavior remains **hardware-untested** until observed on that model/firmware.
2. **Unchecked firmware copies in test mode:** In test mode, returned `gang1NN.bin` dumps and picked files between `1 MiB` and `256 MiB` are accepted and saved privately with SHA-256 readback, marked **not checked** (`verified: False`), and `extend.m` / `script.req` are removed from the card. The app builds without a dump. Only the command line accepts `--rom`, and only for a checked EOS R5 `2.2.1` copy.
3. **No R5 fixed BootInfo or signature reads on other cameras:** Neither `cbasic.inspect_bootinfo()` (file offset `0x3FF8004`) nor the R5 `2.2.1` `BOOTFLAG.TXT` script (`*0xE0100000`, `*0xE3FF8000`) is ever used in test mode. Instead, `cbasic.inspect_untested_dump()` saves the returned copy, removes the script files, optionally byte-compares against the optional firmware copy, and records state `unverified` (reported as `unknown` in the report).
4. **No cross-model builds:** Turning BootDisk on adds no mods until an independent port exists for that camera model and firmware version. Never build or run an R5 `2.2.1` `autoexec.bin` on another camera.
