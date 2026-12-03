# Build and test HelloStickyOS

This guide targets the Seeed Studio reTerminal Sticky and the PlatformIO `sticky` environment.

## Build on macOS or Linux

Clone this repository and initialize its submodules. The FreeInk SDK may already be vendored in the checkout. Use an existing virtual environment if you already build the firmware in one.

```sh
git clone --recurse-submodules https://github.com/aimindseye/hellostickyos.git
cd hellostickyos
python3 -m venv .venv
. .venv/bin/activate
python -m pip install platformio esptool -r requirements.txt
python -m platformio run -e sticky
```

PlatformIO writes `.pio/build/sticky/firmware.bin`. The first build downloads the pinned framework, toolchain, and libraries.

## Update an existing test device

Use the verified serial port and an existing Sticky installation with the matching partition layout. After the build succeeds, flash the application image at offset `0x10000`. The port below is an example. Replace it with the device shown on your computer.

```sh
esptool --chip esp32s3 --port /dev/cu.usbmodemYOURDEVICE --baud 460800 \
  write-flash 0x10000 .pio/build/sticky/firmware.bin
```

A factory image contains a bootloader and a partition table as well as the application. Keep it separate from the application-only procedure above. First-install steps and downloadable release binaries will be documented with the first alpha.

## Device checklist

| Area | Check |
| --- | --- |
| Home and power | Check the local time, Wi-Fi indicator, and battery display. Sleep and wake using Power. |
| Reader | Open a book from the Library, check its title and progress, and resume the saved page. Add a bookmark. Check Define with the selected dictionary and Back from an EPUB footnote. |
| Study | Import a test deck, review cards, and undo one review. Check the daily goal count. |
| Tutor | Start a lesson, confirm an answer, return Home, and resume it. Try a three-question Spiral Review. |
| Voice Studio | Record a short clip, tap Home, and play the saved WAV from the SD card on a computer. |
| PET Room | Check PET setup or reopen the existing PET. Check Care, the Shop, and Back from PET Games. |
| Games Shelf | Open How to play and a game. Verify Back returns to that game's Play screen. Try the shelf before a goal, after a goal, and during quiet hours. |
| Parent Setup | Confirm the PIN prompt, clock settings, and Maintenance → File transfer → Back. |

For a bug report, record the commit, build environment, reproduction steps, and whether it happened on the physical device. Remove personal details from logs and screenshots.
