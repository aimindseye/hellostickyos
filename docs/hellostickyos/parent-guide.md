# HelloStickyOS parent guide

## First-time setup

1. Prepare the card using the [SD card guide](sd-card.md). Keep it with the device so books, bookmarks, study material, and the PET profile stay available.
2. Tap the gear on Home. Choose a six-digit PIN and enter it again to confirm. Close Parent Setup and reopen it to verify the prompt.
3. Check the date, time, and timezone in **Parent Setup → Clock**. Set the timezone in the active `sd/config/parent.json` if it is managed there, then restart and verify the display.
4. Open **Reading** to select the offline dictionary used by **Define**.
5. Open **Study-to-Play** and **Quiet hours** to confirm your rules before handing over the device.

The PIN protects Parent Setup and sensitive PET actions, including PET settings and retirement. You can change it after unlocking. After five incorrect attempts, the device waits one minute before accepting another try. Keep a record of the PIN. Physical access to the SD card allows editing card files directly.

## Parent Setup

| Section | What it controls |
| --- | --- |
| Reading | Offline dictionary, fonts, and optional reading sync settings |
| Study-to-Play | Game gate, required goals, and thresholds |
| Quiet hours | Start and end time and whether to lock games |
| Wi-Fi | Device network selection and connection |
| Clock | Date, time, sync, and active timezone |
| Card text | Flashcard typography |
| Maintenance | File transfer and device information |

Study-to-Play and quiet-hours edits save to the active `parent.json`. When replacing an existing configuration, firmware keeps a `parent.json.bak` copy. Use the 24-hour format for quiet hours. An interval from 21:00 to 07:00 crosses midnight. If quiet-hours game locking is enabled and the clock is unset, the game shelf can stay locked.

## Daily goals and rewards

The defaults require one goal. The day rolls over at 04:00 local time.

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

The Shop belongs to the same PET Room. A meal costs 5 coins, an accessory 15, and furniture or a room background 25. A purchase goes into Care or Decorate. The balance and purchase records are stored on the device. The PET profile and feeding history are on the SD card.

Voice Studio saves WAV recordings to `sd/voice_notes/`. Keep the child’s recordings, books, PIN, Wi-Fi credentials, and study data out of shared screenshots and bug reports. The [device checklist](build-and-test.md#device-checklist) covers the first checks after a firmware update.
