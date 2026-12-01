# Strata Music for Kernora

Strata Music for [Kernora OS](https://github.com/commywork9282-dotcom/Kernora-OS-) and Debian 13. It has the same features as the Mac
app, rebuilt for Linux in Qt 6 / QML (the same technology as Kernora's own apps) with a playful **Material 3 Expressive**
design. Shapes morph and drift, buttons squash and spring, the play button blooms into a turning cookie, the seek bar
waves while music plays, and the colours follow Kernora (or the album cover).

## Install

Download the `.deb` for your computer from [Releases](../../releases): `amd64` for Intel/AMD, `arm64` for ARM. Open it,
or run:

```
sudo apt install ./strata-music_1.0.0_amd64.deb
```

After that, Strata updates itself (Settings › Updates), asking for your password like any other system update.

## Strata Sphere (1.0.1)

Pair Strata on Android with your computer: press the devices button on the player bar (or Settings › Strata Sphere),
then scan the QR code from the phone (Settings › Strata Sphere › Pair with a computer). After that the phone can:

- play this computer like Spotify Connect: play, pause, skip, seek, volume, shuffle, repeat, any song or playlist
- move the song that's playing to the phone or to the computer, carrying on from the same second
- download songs from the computer, or send its own songs here (they land in `~/Music/Strata Music/From your phone`)

It runs on your own network only (port 8737, with a UDP beacon on 8738), and only paired phones get in. Forget a phone
in Settings and it's out.

## Installing on Kernora

Download `strata-music_<version>_amd64.deb` (or `_arm64`) from Releases and open it, or run
`sudo apt install ./strata-music_*.deb`. apt pulls in everything it needs, Strata shows up in the app menu, and on
Kernora its icon is drawn in your Kernora colour, in Kernora's round app shape, and follows it when you change colour.

## What's in it

- **Library:** folders that update by themselves, songs, albums, artists (with photos), favorites, playlists you can
  reorder, smart playlists (Most Played, Recently Played, Never Played, or your own rules), Home, Replay (your year in
  music), duplicates, Edit Info (written into the files), covers and song info from iTunes, Deezer and MusicBrainz, and
  .m3u import/export.
- **Player:** gapless playback, crossfade, a 10-band equalizer with presets, speed from 0.5× to 2× (pitch follows speed,
  or stays put), sleep timer, Up Next you can drag to reorder, picking up where you left off, and every format FFmpeg
  reads, including the Opus/WebM in Android music packs.
- **Full-screen player:** three pages that slide sideways (Lyrics, Now Playing, Artist), the cover cut into a shape you
  choose, a visualizer (bars, mirror, dots, wave), and falling leaves or snow by season.
- **Lyrics:** your own `.lrc` (next to the song, or imported) or LRCLIB. Every word lights up as it's sung, using the
  word timing in the file or spreading each line over its words. There's a nudge per song, "Wrong lyrics?" and "no lyrics".
- **YouTube Music:** search songs, albums, playlists and artists, paste a link, download one song or everything an
  artist made, and start a radio from any song. As on Android and Mac, the YouTube part runs in a tiny hidden browser
  page (QtWebEngine) that only exists while it's needed.
- **Music packs:** add the `…-musicpack.zip` packs from Android, iPhone and Mac, and share songs, albums or playlists as
  packs.
- **Export:** Opus, M4A (AAC), FLAC, WAV or MP3.
- **Desktop:** media keys and Plasma/Kernora media controls (MPRIS), Discord status through the Discord app (no sign-in),
  "now playing" notifications, drag and drop in and out, and opening files from the file manager.

## Build

On Debian 13 / Kernora:

```
sudo apt install build-essential cmake ninja-build pkg-config nodejs npm \
  qt6-base-dev qt6-declarative-dev qt6-multimedia-dev qt6-svg-dev qt6-webengine-dev qt6-webchannel-dev \
  libavformat-dev libavcodec-dev libavutil-dev libswresample-dev libsoundtouch-dev \
  qml6-module-qtquick-controls qml6-module-qtquick-dialogs qml6-module-qtquick-layouts ffmpeg libarchive-tools
(cd engine && npm ci && npx vite build)      # the YouTube engine
cmake -S . -B build -G Ninja && cmake --build build
./build/strata-music
```

`cd build && cpack -G DEB` makes the package. CI (`.github/workflows/linux.yml`) builds both architectures on Debian
13, checks that the app starts, and publishes the release named by the top entry of `release.json` as `linux-vX.Y.Z`.

## Not done yet

- Word timing from the voice itself (the Mac's voice finder). Here, lines without word tags spread their words over the
  line instead.
- Volume levelling between songs (ReplayGain).
- Signing in to YouTube.
