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

Place compatible reader fonts in `/fonts/` or `/.fonts/` at the card root. Choose an installed font under **Parent Setup → Reading**.

The preferred layout is a single `sd/` directory. For books, decks, Tutor, vocabulary, parent configuration, and PET resources, the firmware can also detect eligible content placed directly at the card root or under `sd/sd/`. It chooses each input independently. Keeping one copy under `sd/` makes it easier to tell which file the device is using.

The PET pack must include `graphics.bin`, `home.bin`, `habitat.bin`, `breathing.bin`, `farewell.bin`, and `collection.bin`. Copy the entire pack. Restart the device after adding or moving content so the path scan runs again.

To prepare a fresh card from this repository, run the following command on your computer. It assembles the ZIP from a checksum-verified upstream release.

```sh
python3 tools_local/sticky_sd_resources.py dist/HelloStickyOS-Resources.zip
```

Copy `apps/pet-v2/` from the ZIP to `sd/apps/pet-v2/` on the card. If you use its reader fonts, copy the selected font folders into `/fonts/` at the card root.

## Example parent file

Copy [parent.example.json](parent.example.json) to `sd/config/parent.json` if starting a new card. On an existing card, edit the relevant keys in the current file so you keep its settings. Choose your own timezone from the options supported by the firmware. `America/New_York` is used as an example. The Clock screen shows the active timezone after restart.

Wi-Fi starts off by default, including when the card has saved credentials. To connect manually, open **Parent Setup → Wi-Fi** and turn it on. For an automatic connection at startup, set `network.wifi_auto_connect` to `true` and fill in `network.wifi_ssid` and `network.wifi_password` on the card. The parent PIN is stored on the device.
