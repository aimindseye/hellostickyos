# SD card setup

Create one folder named `sd` at the root of the physical microSD card. Put the following folders inside it.

| Path on the card | Contents |
| --- | --- |
| `sd/books/` | DRM-free EPUB, TXT, and Markdown books |
| `sd/decks/` | Flashcard decks, including TSV files with front, back, and optional tag fields |
| `sd/tutor/grade6/` | Compatible Tutor lesson files in JSON |
| `sd/tutor/grade6/spiral_reviews.json` | The three-question review sets |
| `sd/dicts/<dictionary>/` | One offline dictionary per folder, with matching `.idx` and `.dict` or `.dict.dz` files |
| `sd/dicts/grade6_vocab.txt` | Words for the curriculum word games |
| `sd/apps/pet-v2/` | The PET resource pack |
| `sd/config/parent.json` | Private device configuration |
| `sd/voice_notes/` | Recordings created by Voice Studio |

The preferred layout is a single `sd/` directory. For books, decks, Tutor, vocabulary, parent configuration, and PET resources, the firmware can also detect eligible content placed directly at the card root or under `sd/sd/`. It chooses each input independently. Keeping one copy under `sd/` makes it easier to tell which file the device is using.

The PET pack must include `graphics.bin`, `home.bin`, `habitat.bin`, `breathing.bin`, `farewell.bin`, and `collection.bin`. Copy the entire pack. Restart the device after adding or moving content so the path scan runs again.

## Example parent file

Copy [parent.example.json](parent.example.json) to `sd/config/parent.json` if starting a new card. On an existing card, edit the relevant keys in the current file so you keep its settings. Choose your own timezone from the options supported by the firmware. `America/New_York` is used as an example. The Clock screen shows the active timezone after restart.

Leave network credentials blank when selecting Wi-Fi on the device. If you configure automatic Wi-Fi connection through `parent.json`, put the credentials only on the card. The device reads the parent PIN from its own storage. It is separate from this file.
