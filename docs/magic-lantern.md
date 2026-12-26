# Magic Lantern for the EOS R5

Since 24 December 2026 the main work of this project is a port of [Magic Lantern](https://www.magiclantern.fm/) to the original EOS R5 on firmware `2.2.1`. Magic Lantern has its own menu in the camera, so R Mod's features can be switched on, off and changed there without building a new version.

**There is nothing to download yet.** The port runs on one camera, the owner's, and its code is not published. Everything else in this repository works as before.

## Built on other people's work

The port starts from **[simoneluconi/magiclantern-eosr](https://github.com/simoneluconi/magiclantern-eosr)**, Magic Lantern for the EOS R6 by simoneluconi (GPL-2.0). That project in turn thanks the Magic Lantern developers, andrewpoison, [Lucian Paraian](https://github.com/LucianParaian/magiclantern-r6-raw), [lclevy](https://github.com/lclevy/cbasic_examples) and the CHDK project. Our thanks go to all of them.

This is an unofficial port. The Magic Lantern team, simoneluconi and Canon did not make it and do not support it. Please don't send them reports about it.

## Works on the camera

Tested from 24 to 26 December 2026. "Works" means the owner saw it, and the files or logs from the card agree.

| Feature | Notes |
| --- | --- |
| Start, menu, clean shutdown | The Trash button opens the menu. |
| XPan crop and your five presets | R Mod's own code, now with a switch in the menu. |
| Record sounds | With a volume from 1 to 10. |
| Shutter sound | For the electronic shutter, which is silent on the R5. Choose from five sounds of our own or add your own WAV files. The mechanical shutter gets no extra sound. |
| Shutter count | All shots, and the mechanical shutter on its own. |
| Screenshot | A JPEG saved with your photos, also when you shoot RAW only. A plain picture of the screen without the photo behind it works too. |
| Zebra and histogram | In movie mode. |
| Shutter angle | Checked at 180° only. |
| Recorded LUT | A look saved into the clip while you shoot Canon Log 3. Eight looks tested in 4K. |
| Pre-shoot | See below. |
| Live Photo from a burst | See below. A newer version replaces it. |
| Playing a Live Photo in the camera | A LIVE sign shows in playback. Hold SET and the photo moves in place. The version tested shows about 5 or 6 of its 8 pictures, so it is not smooth yet. |

## Pre-shoot

For the electronic shutter in High-speed continuous+. Hold the shutter button halfway and the camera takes a silent burst, about 15 photos a second. Press fully and you keep the photos from the last half second before the press as well. If you never press fully, nothing is saved.

The photos keep the quality you chose. Canon's white border stays hidden until the full press.

## Live Photos for the iPhone

The camera writes one `.pvt` file next to your photo. AirDrop that file from a Mac and it arrives on the iPhone as **one Live Photo**. Two separate files arrive as a photo and a video instead.

- **Tested on 26 December:** made in the camera from a Pre-shoot burst, with about half a second of movement from before the press.
- **New, not working on a camera yet:** a Live Photo from one normal photo in Single shooting, with 1 to 3 seconds of movement from before the press. The moving part comes from the live view picture and is 640×426. Its first camera test failed because it could not get enough memory. A fix is built and has only run in our simulator.
- Live Photo and Pre-shoot are separate switches. Turning one on turns the other off.
- RAW and C-RAW photos only, and no sound.
- `.pvt` is Apple's own private format, so a future update could change it.

## Known problems

- Switching the camera off while a burst is still being saved: Magic Lantern then writes its settings at the same moment. Seen in the simulator, not solved. Let the burst finish first.
- A screenshot in live view with a crop on had a black picture behind the text. A fix is built, but the camera has not clearly confirmed it.

## Coming next

- Playback opens on the photo you pressed for, and you choose among the earlier ones.
- Smoother playing of Live Photos in the camera.

## Not tested on a camera yet

8K, 4K 120p, 4K HQ on its own, other shutter angles, clips longer than 29:59, 24.00p, the anamorphic preview, the other on-screen tools, the file manager and Lua scripts.

## What it leaves alone

It does not write Canon's settings, the camera's flash memory or its firmware, and it writes no file while Canon records. As with R Mod, the [BootDisk setting](getting-started.md) has to be on, and it stays on.
