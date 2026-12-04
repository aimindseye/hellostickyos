# HelloStickyOS parent guide

## First-time setup

1. Prepare the card using the [SD card guide](sd-card.md). Keep it with the device so books, bookmarks, study material, and the PET profile stay available.
2. Tap the gear on Home. Choose a six-digit PIN and enter it again to confirm. Close Parent Setup and reopen it to verify the prompt.
3. Check the date, time, and timezone in **Parent Setup → Clock**. Use **Set date and time** to set the clock offline. If `parent.json` manages the timezone, update that file and restart. Internet time sync uses Wi-Fi.
4. Open **Reading** to select the offline dictionary used by **Define**. Add fonts to the microSD card using the [SD card guide](sd-card.md).
5. Open **Study-to-Play** and **Quiet hours** to confirm your rules before handing over the device.

The PIN protects Parent Setup and sensitive PET actions, including PET settings and retirement. You can change it after unlocking. After five incorrect attempts, the device waits one minute before accepting another try. Keep a record of the PIN. Physical access to the SD card allows editing card files directly.

## Parent Setup

| Section | What it controls |
| --- | --- |
| Reading | Offline dictionary and installed SD-card fonts |
| Study-to-Play | Game gate, required goals, and thresholds |
| Quiet hours | Start and end time and whether to lock games |
| Wi-Fi | Turn Wi-Fi on or off and choose a network. Wi-Fi starts off by default. |
| Clock | Date, time, sync, and active timezone |
| Card text | Flashcard typography |
| Maintenance | Device information |

Study-to-Play and quiet-hours edits save to the active `parent.json`. When replacing an existing configuration, firmware keeps a `parent.json.bak` copy. Use the 24-hour format for quiet hours. An interval from 21:00 to 07:00 crosses midnight. If quiet-hours game locking is enabled and the clock is unset, the game shelf can stay locked.

## Daily goals and rewards

Open **Parent Setup → Study-to-Play → Goal rule** to choose how games unlock. **Any 1 goal (default)** lets the child choose a category. You can also require any two, all three, or a specific combination such as Reading + Flashcards. The day rolls over at 04:00 local time.

| Goal category | Default threshold |
| --- | --- |
| Reading | 15 active minutes |
| Flashcards | 20 cards reviewed |
| Tutor | 80% on a lesson or 2 correct answers on a 3-question Spiral Review |

Tutor lessons and Spiral Reviews count toward the same goal category. Reading time follows page turns. Leaving a book open idle does not count the entire time as reading.

| Reward | Default |
| --- | ---: |
| Complete the required daily goals | 25 Star Coins |
| Pass a Tutor lesson | 20 Star Coins |
| Pass a Spiral Review | 15 Star Coins |
| Qualifying game win | 5 Star Coins |

The coin values live under `study_to_play.rewards` in the parent configuration. Undoing a card review can remove a completed goal and reverse the daily bonus it earned.

## PET Room and recordings

On HelloStickyOS, PET Room uses **Relaxed** mode. Reading still helps a pet grow, and a break from reading cannot cause the pet to pass away. The first time an existing pet is opened after the update, the new mode applies before the app checks past reading. Existing companions, progress, and album entries carry over. Any loss recorded before the update stays in the album. PET minigames follow the same Study-to-Play and quiet-hours rules as the Games Shelf.

The Shop belongs to the same PET Room. A meal costs 5 coins, an accessory 15, and furniture or a room background 25. A purchase goes into Care or Decorate. The balance and purchase records are stored on the device. The PET profile and feeding history are on the SD card.

Voice Studio saves WAV recordings to `sd/voice_notes/`. Keep the child’s recordings, books, PIN, Wi-Fi credentials, and study data out of shared screenshots and bug reports. The [device checklist](build-and-test.md#device-checklist) covers the first checks after a firmware update.

## Reset the device

A fresh start requires clearing saved state on the microSD and the Sticky’s internal settings. This also resets bookmarks, study progress, Tutor resume, the PET save, Star Coins, and the Parent PIN. Back up anything you want to keep to your computer first.

### Clear microSD state

1. Power off the Sticky and remove the microSD. Open the card on your computer and show hidden files.
   - **Windows 11** — In File Explorer, open **This PC** and select the card drive. Choose **View → Show → Hidden items**. Turn on **File name extensions** in the same menu so you can identify `parent.json.bak` and `parent.json.tmp`.
   - **Windows 10** — In File Explorer, open the card drive. On the **View** tab, check **Hidden items** and **File name extensions**. See [Microsoft’s File Explorer guide](https://support.microsoft.com/en-us/windows/experience/fileexplorer/file-explorer-in-windows).
   - **macOS** — Open the card in Finder and press **Command+Shift+.**.
2. Move the `.crosspoint` folder from the card root to a backup folder on your computer, then confirm it is gone from the card. This clears reading history, recent books, saved pages, bookmarks, deck review history, and the PET save from the device. The device creates a fresh folder at startup.
3. To restore the built-in parent defaults, move `parent.json`, `parent.json.bak`, and any `parent.json.tmp` off the card. Check `sd/config/`, `config/`, and `sd/sd/config/`, since the firmware checks all three locations and can load a backup.
4. Keep the books, deck sources, Tutor lessons, dictionaries, fonts, and PET artwork on the card. Move `sd/voice_notes/` to your computer too if you want a fresh recording list. If you moved finished books to a separate folder on an older firmware build, put the books themselves back in `sd/books/` to see them in **Unopened**.

### Clear internal settings over USB

Leave the microSD card out and connect the Sticky with a USB data cable. Use the instructions for your computer. Both commands check the installed partition table before clearing the NVS settings partition. The installed firmware stays on the device.

#### Windows (PowerShell)

1. Open **Device Manager → Ports (COM & LPT)**. Unplug and reconnect the Sticky to identify which port appears for it, such as `COM5`. Close any serial monitor that is using that port. See [Espressif’s serial port guide](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-options.html#serial-port-port-p).
2. Open **PowerShell** and use the Python environment you normally flash with. If esptool 5 is missing from that environment, run `python -m pip install "esptool>=5,<6"`.
3. Paste the whole block into PowerShell and enter the Sticky’s COM port when prompted.

```powershell
$port = Read-Host "Enter the Sticky COM port (for example, COM5)"
if ($port -notmatch '^COM[1-9][0-9]*$') {
    throw "Enter a COM port such as COM5."
}

$partitionTable = [System.IO.Path]::GetTempFileName()
try {
    python -m esptool --chip esp32s3 --port $port read-flash 0x8000 0x1000 $partitionTable
    if ($LASTEXITCODE -ne 0) {
        throw "Could not read the partition table. Internal settings were not erased."
    }

    @'
import struct
import sys
from pathlib import Path

partition_table = Path(sys.argv[1]).read_bytes()
expected = (0x50AA, 1, 2, 0x9000, 0x5000, b"nvs".ljust(16, b"\x00"), 0)
if len(partition_table) != 0x1000 or struct.unpack_from("<HBBII16sI", partition_table) != expected:
    raise SystemExit("Unexpected partition layout. Internal settings were not erased.")
'@ | python - $partitionTable
    if ($LASTEXITCODE -ne 0) {
        throw "Partition verification failed. Internal settings were not erased."
    }

    python -m esptool --chip esp32s3 --port $port erase-region 0x9000 0x5000
    if ($LASTEXITCODE -ne 0) {
        throw "The settings erase did not complete. Check the esptool output before continuing."
    }
} finally {
    Remove-Item -LiteralPath $partitionTable
}
```

#### macOS or Linux (Terminal)

Use the Python environment you normally flash with, with esptool 5 installed. Replace the example below with your Sticky’s serial port.

```sh
port=/dev/cu.usbmodemYOURDEVICE
partition_table="$(mktemp)"
python -m esptool --chip esp32s3 --port "$port" read-flash 0x8000 0x1000 "$partition_table" &&
python - "$partition_table" <<'PY' &&
import struct
import sys
from pathlib import Path

partition_table = Path(sys.argv[1]).read_bytes()
expected = (0x50AA, 1, 2, 0x9000, 0x5000, b"nvs".ljust(16, b"\x00"), 0)
if len(partition_table) != 0x1000 or struct.unpack_from("<HBBII16sI", partition_table) != expected:
    raise SystemExit("Unexpected partition layout. Internal settings were not erased.")
PY
python -m esptool --chip esp32s3 --port "$port" erase-region 0x9000 0x5000
```

See the [Espressif esptool command reference](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html#erase-flash-erase-flash-erase-region).

Power off, reinsert the card, and restart. Before opening a book, check that **Read → Opened** and **Bookmarks** are empty, and that there is no **Continue Reading** book on Home. Books should appear in **Unopened**. Open **Parent Setup** to choose a new PIN, then check the date, time, and timezone.
