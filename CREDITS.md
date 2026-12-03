# Credits and licensing

## Firmware lineage

| Project | Contribution |
| --- | --- |
| [CrossNext for Sticky](https://github.com/loitq07/CrossNext-for-Sticky) by Loi Tran | The direct starting point for the Seeed reTerminal Sticky port. |
| [CrossNext](https://github.com/manuelx900/CrossNext) by manuelx900 and contributors | The reader, Toybox app framework, flashcard and study tools, PET companion, and e-ink games inherited through the Sticky port. |
| [CrossPlay](https://github.com/ma-r-s/crossplay) by Mario Ruiz and contributors | The firmware layer underlying CrossNext. |
| [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) by the CrossPoint Reader organization and contributors | The original e-reader firmware and reading engine. |
| [FreeInk SDK](https://github.com/ma-r-s/freeink-sdk) and [Open X4 E-Paper Community SDK](https://github.com/open-x4-epaper/community-sdk) | Device support and e-paper drivers. See the vendored SDK's [license](freeink-sdk/LICENSE) and [notices](freeink-sdk/NOTICE) for its other contributors. |
| [Seeed Studio](https://www.seeedstudio.com/) | The reTerminal Sticky hardware. |

## Additional projects

- [Sticky OS](https://github.com/Sticky-OS/sticky-os) and its contributors for Tutor7 and the Sticky OS workflows referenced during HelloStickyOS development. [Original MIT license](licenses/Sticky-OS-MIT.txt).
- [Sticky Toybox](https://github.com/z4b333/sticky-toybox) by z4b333 for the Tower of Hanoi code inherited through CrossNext. [Original MIT license](licenses/Sticky-Toybox-MIT.txt) and [upstream component notices](https://github.com/z4b333/sticky-toybox/blob/master/THIRD-PARTY.md).
- [CrossInk](https://github.com/uxjulia/CrossInk) for the design references and optional reader font sources credited by CrossNext. The original [CrossInk notice](licenses/CrossInk-MIT.txt) and each font license remain with the assets.
- [CrossDiTo](https://github.com/dito94/CrossDiTo) and [VCodex](https://github.com/franssjz/cpr-vcodex) for community work acknowledged upstream. VCodex was a reference for reading statistics and vocabulary workflows.
- The [ported-project table in Third-party notices](THIRD-PARTY-NOTICES.md#ported-mit-projects-reterminal-sticky-playground--pocketplay) retains the authors and source links for PocketPlay, EDC Sticky, Sticky Lab, Sticky Lotus, and the other inherited community modules. The HelloStickyOS launcher presents the curated set described in this repository’s guides.

## Artwork and component terms

The HelloStickyOS Home illustration was created by the project maintainer with an LLM. The source identifies a Hello Kitty character reference. [Hello Kitty is a Sanrio character](https://www.sanrio.com/pages/sanrio-intellectual-property-info).

The repository's [MIT license](LICENSE) preserves the CrossPoint Reader and CrossPlay copyright notices. The [third-party notices](THIRD-PARTY-NOTICES.md), [component license files](licenses/), and vendored notices record separate terms for libraries, ports, fonts, dictionaries, and assets. Keep the applicable notices with source, resource, and firmware distributions.
