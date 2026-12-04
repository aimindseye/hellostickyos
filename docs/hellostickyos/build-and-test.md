# Build and test HelloStickyOS

This guide targets the Seeed Studio reTerminal Sticky and the PlatformIO `sticky` environment.

## Build on macOS or Linux

Clone this repository and initialize its submodules. The checkout includes the FreeInk SDK sources. If you already build HelloStickyOS in a Python 3.14 environment, activate that environment and run the build command from your checkout.

```sh
git clone --recurse-submodules https://github.com/aimindseye/hellostickyos.git
cd hellostickyos
python3.14 -m venv .venv
. .venv/bin/activate
python -m pip install platformio esptool -r requirements.txt
python -m platformio run -e sticky
```

PlatformIO writes `.pio/build/sticky/firmware.bin`. The first build downloads the pinned framework, toolchain, and libraries.

The default target is `sticky`, so `python -m platformio run` also builds it. For a release build, run `python -m platformio run -e gh_release_sticky`. The release binary is `.pio/build/gh_release_sticky/firmware.bin`.

## Pull request checks

The **HelloStickyOS CI / Build Sticky firmware** check runs on pull requests to `main`. It checks the documentation and bundled wallpapers, then builds both firmware targets on Linux. You can run the same firmware build locally with `python -m platformio run -e sticky -e gh_release_sticky`.

Run the workflow manually from the **HelloStickyOS CI** entry in the repository's **Actions** tab.

To package a tested firmware binary for GitHub Releases, see [Publish a HelloStickyOS release](publishing.md).

## Update an existing test device

Use the verified serial port and an existing Sticky installation with the matching partition layout. After the build succeeds, flash the application image at offset `0x10000`. The port below is an example. Replace it with the device shown on your computer.

```sh
esptool --chip esp32s3 --port /dev/cu.usbmodemYOURDEVICE --baud 460800 \
  write-flash 0x10000 .pio/build/sticky/firmware.bin
```

A factory image contains a bootloader and a partition table as well as the application. The application-only update preserves saved state. To clear saved state, follow [Reset the device](parent-guide.md#reset-the-device).

## Device checklist

| Area | Check |
| --- | --- |
| Home and power | Check the local time, Wi-Fi indicator, and battery display. Sleep and wake using Power. |
| Reader | Add a bookmark and resume an EPUB. In Define, verify the looked-up text stays highlighted and page controls appear only when needed. Check bold matches in book search and Back from a footnote. |
| Study | Browse by subject and check the deck title in the list, deck detail, and review. Review cards, undo a review, and check the goal count. |
| Tutor | Pick a subject, start a lesson, check an answer, return Home, and resume it. Try a three-question Spiral Review. |
| Voice Studio | Record a short clip, tap Home, and play the saved WAV from the SD card on a computer. |
| PET Room | Check that new and existing pets show Relaxed. On a test card with a stricter-mode pet, verify it stays active when you open it after a long reading gap. Check Care, the Shop, and PET Games. |
| Games Shelf | Verify the default unlock after any one goal, a selected goal combination, and the quiet-hours lock. |
| Parent Setup | Verify Wi-Fi starts off and the clock can be set offline. Check the PIN prompt and Maintenance → Device information → Back. |

For a bug report, record the commit, build environment, reproduction steps, and whether it happened on the physical device. Remove personal details from logs and screenshots.
