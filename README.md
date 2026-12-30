# R Mod

**Unofficial mods for Canon EOS R cameras.** They add features Canon doesn't offer, such as an XPan panorama crop, screenshots and a shutter count in the menu.

R Mod is made for the whole EOS R system, but each camera needs its own version. **Only the original EOS R5 is supported, and only firmware `2.2.1` is tested.** [Help bring it to your camera](#which-cameras-work).

## What it can do

| Feature | What you get |
| --- | --- |
| **XPan crop** | A 2.71:1 panorama in live view, in playback and in the saved photo. The RAW file keeps the whole picture. It takes the place of Canon's 16:9. |
| **Crop presets** | Five crops of your own, each with a ratio from 16:9 to 4:1 and a name. Choose and change them in the camera. |
| **Screenshots** | Press RATE to save a picture of the camera's screen. |
| **Recording sounds** | A short sound when a movie starts and when it ends. |
| **Shutter count** | The camera's total number of shots, in the Setup menu (English menus only). |
| **Framing lines** | A cross, a grid or the edges of another shape such as 2.39:1 or 9:16 over the live picture, for photos and video, never in your recording. Seen on a camera; not every format is checked yet. |
| **False color** | Six colours over the live picture show the exposure of a video, painted by the camera's own zebra hardware and switched by Canon's menu item Zebra, on request with a small key to the colours. Never in your recording. On an EOS R5 with `2.2.1` the colours were on in 16 movie modes in an automatic test; the levels were not compared with a gray card, and the key was not looked at. |
| **Waveform, RGB parade, vectorscope** | A diagram over the live picture shows how bright each part of a video is, in one or in red, green and blue, or which colours it has, also while you record. Made by the camera's own waveform hardware, for which Canon has no menu on the EOS R5: you choose the diagram in the Setup menu, where an entry of Canon's gets its name, or on pages of their own for all the video tools, with size, gain, opacity and the viewfinder (`--video-menu`; seen on a camera on the rear screen, without gaps; the main dial did not change the tab there, which is repaired but not yet shown on a camera). A row of buttons over the live picture sets them while you film, and a finger moves the diagram (`--quick-row`, seen on a camera). A larger histogram can stand there too (`--histogram`, seen on a camera), or a CIE diagram of the colours in the picture (`--cie-diagram`, seen on a camera, but not in 4K at 120p; that is repaired and not yet shown on a camera), and all of them over a photo or a paused clip in playback (`--playback-scopes`, seen on a camera over the start image of a clip only). In 8K MP4 and in 4K at 100p and 120p the diagrams need one option more (`--scopes-fast-modes`, seen on a camera in 8K MP4 and in 4K at 120p, not at 100p). Never in your recording. Needs firmware 1.8.1 or newer. Lines and numbers help to read it, and the vectorscope has boxes for the colours of a colour bar and a line for skin. On an EOS R5 with `2.2.1` an automatic test showed waveform, parade and vectorscope in 16 movie modes, in standby and while recording; the values were not compared with a known signal. [Test results](src/experimental/video_tools/docs/tested.md). |
| **Your own sounds** | Your own clips at startup and when you take a photo. This version hasn't been tested on a camera yet; an earlier private one worked. |

You choose which ones to include. Your own sounds are a separate build and can't be combined with the others.

How each one works: [user guide](docs/usage.md). What was tested: [test history](docs/evidence.md). What may come next: [ideas and research](docs/research.md) and the [open issues](https://github.com/WhiteAvocad0/r-mod/issues).

## Coming next: Magic Lantern

We are now building **Magic Lantern for the EOS R5**, with R Mod's features in its menu, so you can switch each one on and off in the camera. XPan, screenshots, a shutter sound for the electronic shutter, recorded LUTs and pre-shooting already work on our test camera. There is no download yet.

[What works, what was tested and what is in work](docs/magic-lantern.md). It is based on [simoneluconi's Magic Lantern for the EOS R6](https://github.com/simoneluconi/magiclantern-eosr).

## Which cameras work

| Camera | Status |
| --- | --- |
| EOS R5, firmware `2.2.1` | Works. Tested on one camera. |
| EOS R5 on [other firmware](docs/usage.md#firmware-versions) | Can be built without XPan, the video tools from `1.8.1` on. Prepared, not run on a camera yet. |
| Every other EOS R camera, including the R5 C, R5 Mark II and R6 series | Not yet |

> [!CAUTION]
> Never use an R5 build on another camera, or on a firmware that it was not built for. Don't change your firmware to make it fit.

**Have another EOS R camera?** You can help:

- **Owners:** follow the [10-minute guide with pictures](docs/test-your-camera.md). You choose your camera in the app, optionally try or skip the camera setup steps, and send a short report, so we know which cameras people are waiting for.
- **Developers:** read the [porting guide](docs/porting.md), then open a [port request](https://github.com/WhiteAvocad0/r-mod/issues/new?template=port-request.yml).

## Before you start

- **This is experimental.** It can freeze the camera, show an error or lose files on the card. Use a spare card and back up your photos.
- **One step stays on inside the camera.** The camera's BootDisk setting has to be turned on once and stays on after you format or remove the card. While BootDisk is on, a bootable card without `autoexec.bin` can stop the camera from starting. R Mod Assistant also includes a way to turn card startup off again on EOS R5 `2.2.1` (not tested on a camera yet).
- **There is no ready-made mod to download.** You build it on your computer. The build holds nothing of Canon's firmware: the camera checks its own firmware at each start and uses what it needs from there.
- **To go back to normal,** turn the camera off, take the card out and turn it on again. This worked on the test camera, but it can't be promised for every problem.

## Get started

Follow the **[Getting started guide](docs/getting-started.md)**. It goes from checking your camera to the first test.

There are two ways to build:

- **With a window:** [R Mod Assistant](docs/gui.md) for Mac and Windows leads you through every step. [Download version 0.2.0](https://github.com/WhiteAvocad0/r-mod/releases/tag/app-v0.2.0). It is a prototype. Version 0.2.0 still asks for a copy of your camera's firmware; the next version won't.
- **With commands:** you need Python 3.11 or newer and the GNU Arm toolchain 15.2.1. For example, XPan with crop presets:

  ```sh
  python3 tools/build.py \
    --profile xpan-crop \
    --crop-ratio camera \
    --toolchain /path/to/arm-none-eabi-15.2.1/bin \
    --output build/my-r5-xpan
  ```

  The [user guide](docs/usage.md#4-build-offline) has the commands for every feature.

You can also let an AI assistant help you, with this [ready-made prompt](docs/agent-setup.md#the-prompt).

## Get help or report a test

- [Report an XPan test](https://github.com/WhiteAvocad0/r-mod/issues/new?template=xpan-test-report.yml)
- [Report any other R5 test](https://github.com/WhiteAvocad0/r-mod/issues/new?template=r5-test-report.yml)

Never upload firmware copies, photos or card images.

## For developers

You can run the tests without a camera or firmware copy. You only need Python and a C compiler:

```sh
git clone https://github.com/WhiteAvocad0/r-mod.git
cd r-mod
python3 -m unittest discover -s tests
```

- [How it works](docs/how-it-works.md)
- [XPan in detail](docs/xpan.md)
- [Screenshots in detail](docs/screenshot.md)
- [Address list](docs/addresses.md)
- [Video tools](src/experimental/video_tools/README.md), with a user guide in [English](src/experimental/video_tools/docs/user-guide.md), [简体中文](src/experimental/video_tools/docs/user-guide.zh_CN.md), [Español](src/experimental/video_tools/docs/user-guide.es.md), [Deutsch](src/experimental/video_tools/docs/user-guide.de.md) and [Français](src/experimental/video_tools/docs/user-guide.fr.md)
- [Video tools: the files](src/experimental/video_tools/docs/files.md)
- [Porting the video tools to another camera](src/experimental/video_tools/docs/porting-to-another-camera.md)
- [Large cards (SDXC)](docs/sdxc.md)
- [Porting guide](docs/porting.md)

## License and credits

[GPL-2.0-or-later](LICENSE), without any warranty. The Canon Basic firmware-signature check and `BOOTFLAG.TXT` pattern for BootDisk are adapted from the EOS R6 Magic Lantern project ([`simoneluconi/magiclantern-eosr`](https://github.com/simoneluconi/magiclantern-eosr), GPL-2.0), which builds on [`lclevy/cbasic_examples`](https://github.com/lclevy/cbasic_examples) (including Coon's signature check). See also the [third-party notices](THIRD_PARTY_NOTICES.md). R Mod is not made, supported or approved by Canon.
