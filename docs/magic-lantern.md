# Magic Lantern for the EOS R5

Since 24 December 2026 the main work of this project is a port of [Magic Lantern](https://www.magiclantern.fm/) to the original EOS R5 on firmware `2.2.1`. Magic Lantern has its own menu in the camera, so R Mod's features can be switched on, off and changed there without building a new version.

**There is nothing to download yet.** The port runs on one camera, the owner's, and its code is not published. Everything else in this repository works as before.

## Built on other people's work

The port starts from **[simoneluconi/magiclantern-eosr](https://github.com/simoneluconi/magiclantern-eosr)**, Magic Lantern for the EOS R6 by simoneluconi (GPL-2.0). That project in turn thanks the Magic Lantern developers, andrewpoison, [Lucian Paraian](https://github.com/LucianParaian/magiclantern-r6-raw), [lclevy](https://github.com/lclevy/cbasic_examples) and the CHDK project. Our thanks go to all of them.

This is an unofficial port. The Magic Lantern team, simoneluconi and Canon did not make it and do not support it. Please don't send them reports about it.

## Works on the camera

Tested on 24 and 25 December 2026. "Works" means the owner saw it, and the files or logs from the card agree.

| Feature | Notes |
| --- | --- |
| Start, menu, clean shutdown | The Trash button opens the menu. |
| XPan crop and your five presets | R Mod's own code, now with a switch in the menu. |
| Record sounds | With a volume from 1 to 10. |
| Shutter count | All shots, and the mechanical shutter on its own. |
| Screen file | A picture of the camera's screen, without the photo behind it. |
| Zebra and histogram | In movie mode. |
| Shutter angle | Checked at 180° only. |
| Recorded LUT | A look saved into the clip while you shoot Canon Log 3. Eight looks tested in 4K. |
| Photo taken by Magic Lantern | One photo, or a half-second silent burst of 8. The first step towards pre-shooting. |

## In work

| Feature | State |
| --- | --- |
| JPEG screenshot | R Mod's version needs a JPEG photo on the card, so it refuses when you shoot RAW only. With a crop on, a screenshot taken in live view has a black picture behind the text. Both are being fixed. |
| Pre-shoot | A silent burst starts at the half-press, so you also have the photos from just before the full press. Every photo is saved; the times can be set. Not on a camera yet. |
| Live Photo | See below. The camera part is not on a camera yet. |
| Playing a Live Photo in the camera | Hold SET on the photo in playback, and Canon's own player shows its clip. Being looked into. |

## Live Photos for the iPhone

What we know after tests with photos and clips from the R5, a Mac and an iPhone on 25 December 2026:

- A photo and a clip from the R5 can be joined into a real Live Photo. It works in the Photos app on the Mac.
- Sent by AirDrop as two files, they arrive as a photo and a separate video. Packed as one `.pvt` file, they arrive as **one Live Photo, with sound**.
- The full-size JPEG inside a RAW photo can be used, and the clip does not have to be converted. So the camera should be able to make the `.pvt` file by itself. That is the plan: an ON/OFF switch, your photo saved in the format you chose, and the `.pvt` as an extra file.
- The clip shows what happens **after** the photo and starts about 1 to 2 seconds late, because the camera first has to save the photo. An iPhone also records the moment before.
- `.pvt` is Apple's own private format, so a future update could change it.

## Not tested on a camera yet

8K, 4K 120p, 4K HQ on its own, other shutter angles, clips longer than 29:59, 24.00p, the anamorphic preview, the other on-screen tools, the file manager and Lua scripts.

## What it leaves alone

It does not write Canon's settings, the camera's flash memory or its firmware, and it writes no file while Canon records. As with R Mod, the [BootDisk setting](getting-started.md) has to be on, and it stays on.
