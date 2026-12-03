# HelloStickyOS

HelloStickyOS is a reading, study, and play firmware for the Seeed Studio reTerminal Sticky. It gives a sixth grader six places to go from Home without an open web browser or social feed. A parent can set daily study goals and quiet hours from a PIN-protected setup screen.

**Status** · Alpha firmware for the Seeed Studio reTerminal Sticky. See the [release notes](docs/hellostickyos/release-notes.md) for this update.

| From Home | What you can do |
| --- | --- |
| **Read** | Open a DRM-free EPUB, TXT, or Markdown book. Find opened books, reading progress, and bookmarks in the Library. |
| **Study** | Find flashcard decks by subject and review them using spaced repetition. |
| **Tutor** | Work through a short lesson and check what you learned. Resume an unfinished lesson or try a Spiral Review. |
| **Voice Studio** | Record a WAV file to the SD card. |
| **PET Room** | Raise a reading companion in Relaxed mode, decorate its room, and spend earned Star Coins in the Shop. |
| **Games Shelf** | Play the curated games when study goals and quiet hours allow it. |

## Start here

- [Child guide](docs/hellostickyos/child-guide.md) for reading, studying, and playing.
- [Parent guide](docs/hellostickyos/parent-guide.md) for setup, the PIN, study goals, quiet hours, and [resetting the device](docs/hellostickyos/parent-guide.md#reset-the-device).
- [SD card setup](docs/hellostickyos/sd-card.md) for books, decks, Tutor files, dictionaries, and PET resources.
- [Build and device testing](docs/hellostickyos/build-and-test.md) for the PlatformIO build and device checklist.
- [Change log](CHANGELOG.md) for the history of changes.
- [Credits and licensing](CREDITS.md) for upstream projects, maintainers, and component notices.

## Source layout

HelloStickyOS features live primarily in `src/hellosticky/`. The launcher, Reader, study apps, PET Room, and shelf also use shared application code in `src/`. The vendored SDK, shared libraries, and build tools are in `freeink-sdk/`, `lib/`, `scripts/`, and `scripts_local/`.

Inherited CrossNext, CrossPlay, and CrossPoint documentation is available under [docs](docs/README.md) as engineering reference. Use the guides above for this device and firmware.

## License

The repository-level firmware license is [MIT](LICENSE). Individual software components, fonts, and resources retain their own terms and copyright notices. See [Credits](CREDITS.md) and [Third-party notices](THIRD-PARTY-NOTICES.md).
