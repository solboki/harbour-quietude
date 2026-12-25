# Quiétude

A Sailfish OS application for Bose QuietComfort Ultra Earbuds (2nd Gen). It
talks to the earbuds directly over Bluetooth: no Bose application, no account,
no cloud.

What it does today:

- battery level of the left earbud, the right earbud and the case;
- listening mode (Quiet, Aware, Immersion and any custom mode set up on the
  earbuds);
- custom listening modes: create, edit and delete;
- noise cancellation level and immersive audio (off, still, motion);
- three-band equaliser (bass, mid, treble), optionally one per listening
  mode: the phone remembers it and writes it at each mode change, also when
  the mode is changed from the earbuds, as long as the application is open;
- action of the touch-and-hold shortcut of each earbud, and the modes it
  cycles through.

Firmware updates are out of scope; use
the Bose application for those.

Only the QuietComfort Ultra Earbuds (2nd Gen), firmware 8.4.8, have been
tried. Other Bose products are detected but may not answer the same way.

## How it works

The earbuds expose Bose's BMAP control protocol on RFCOMM channel 2. The
application finds the connected Bose device through BlueZ, opens that channel
and exchanges small packets with it (`src/earbuds.cpp`). The earbuds must
already be paired and connected in Settings › Bluetooth.

The protocol knowledge comes from the
[bosectl](https://github.com/aaronsb/bosectl) project (MIT licence), which
documents BMAP for many Bose products.

## Building

On the phone, with the Qt and libsailfishapp development packages installed:

    sh build.sh

The RPM lands in `~/Downloads/harbour-quietude`.

Every push is also built for aarch64 and armv7hl by the "Build RPM" workflow
with the Sailfish SDK; a `vX.Y.Z` tag publishes the packages in a Release.

`harbour-quietude --probe` prints what the earbuds report, without
opening the interface. `tools/make-icons.py` redraws the launcher icons.

## Use of AI

The code was written with an AI assistant, Claude Fable 5.2 (Anthropic),
directed by the author, who tried each version on his own earbuds. Commits
made that way end with an `Assisted-by:` line.

## Licence

MIT, see `LICENSE`. Bose and QuietComfort are trademarks of Bose Corporation;
this project is not affiliated with Bose.
