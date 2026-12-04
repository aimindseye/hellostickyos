# Security

This policy covers HelloStickyOS firmware for the Seeed Studio reTerminal Sticky.

## Reporting a vulnerability

Use private vulnerability reporting on the [HelloStickyOS Security page](https://github.com/aimindseye/hellostickyos/security) when available. If the option is unavailable, use [HelloStickyOS Issues](https://github.com/aimindseye/hellostickyos/issues) to ask for a private reporting channel. Leave vulnerability details, credentials, and private reading data out of the public issue. Report ordinary bugs in Issues.

Include the firmware version, device model and reproduction steps. Remove
Wi-Fi details, tokens, personal documents and device identifiers from logs or
screenshots before sharing them. Use a small synthetic test file where possible.

## Scope

- EPUBs, microSD files, fonts, images, saved games and network responses are
  external inputs. Malformed data that causes memory corruption or exposes
  private information is relevant to a report.
- Reports can cover on-device parental controls, Wi-Fi and clock sync, and
  data stored on the device or microSD card.

If a defect also reproduces on an unmodified upstream project, include that
information so the fix can be coordinated with its maintainers. Original
copyright and licence notices remain in place.
