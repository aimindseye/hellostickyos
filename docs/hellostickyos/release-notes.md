# HelloStickyOS alpha update

For the Seeed Studio reTerminal Sticky.

## What’s new

- **PET Room** uses Relaxed mode for new and existing pets. Reading helps the pet grow and earn items at its own pace. Taking a break from reading cannot cause a pet to pass away.
- **Study-to-Play** defaults to any one daily goal. Parents can require any two, all three, or a specific combination of Reading, Flashcards, and Tutor. PET minigames use the same rules and quiet hours as the Games Shelf.
- **Wi-Fi** starts off by default. You can set the clock manually without Wi-Fi or turn on Wi-Fi for internet time sync. Maintenance no longer includes file transfer. HelloStickyOS uses installed SD card fonts and has no KOReader account setup or font download.
- **Reader** keeps the looked-up text highlighted while an offline dictionary result is open. Definition navigation appears when there are more pages. EPUB font sizes have descriptive labels, and book search results show matches in bold.
- **Study and Tutor** group decks and lessons by subject, including ELA, Math, NJSLA, and Spiral Review when available. Study shows readable deck titles in place of filenames.

## Updating from the previous alpha

Back up the microSD card before updating. The application update keeps saved books and learning progress. PET Room applies Relaxed mode on the first open, before checking reading activity. Past album entries carry over.

If an existing `parent.json` sets `network.wifi_auto_connect` to `true` and contains credentials, it still enables a connection at startup. Set the option to `false` for an offline start. Existing Study-to-Play thresholds and quiet hours carry over. Choose **Parent Setup → Study-to-Play → Goal rule** to change how goals combine.

- [Child guide](child-guide.md)
- [Parent guide](parent-guide.md)
- [SD card setup](sd-card.md)
- [Build and device testing](build-and-test.md)
- [Reset the device](parent-guide.md#reset-the-device)
