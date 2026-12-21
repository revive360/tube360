<a href="https://github.com/revive360/catalog/blob/main/generated/apps/tube360.md"><img align="right" width="128" src="https://raw.githubusercontent.com/revive360/catalog/main/generated/badges/tube360-medal.svg" alt="Revive360 Project medal"></a>

# YouTube on Xbox 360. No PC needed.

<p align="center">
  <img src="docs/img/hero.jpg" alt="Tube360 running on an Xbox 360: a YouTube-style home grid" width="100%">
</p>

<p align="center">
  <a href="https://github.com/revive360/catalog/blob/main/generated/apps/tube360.md"><img src="https://raw.githubusercontent.com/revive360/catalog/main/generated/badges/tube360.svg" alt="Revive360 Official" height="28"></a><br>
  <a href="https://github.com/revive360/tube360/releases/latest"><img src="docs/img/badges/release.svg" alt="Release v0.4.6"></a>
  <img src="docs/img/badges/xbox360.svg" alt="Xbox 360">
  <img src="docs/img/badges/console-first.svg" alt="Console-first H.264">
  <a href="LICENSE"><img src="docs/img/badges/license.svg" alt="Source-available"></a>
</p>

<p align="center">
  <b>English</b> · <a href="README.pt-BR.md">Português</a>
</p>

> [!TIP]
> **Tube360 is free and source-available.** If it brought your old console back to life, **give the repo a ⭐**. It's the only thing I ask, and it's how other people find it.

**Tube360** is a native YouTube client for the Xbox 360. Open the `.xex` from Aurora, FSD or XeXMenu and watch YouTube **directly on the console, without a PC**. Your account, history, subscriptions, library, Music, Shorts player, phone Cast and Google Nest sound run on the Xbox too, and your phone can be the remote. v0.3.2 is the last version with a companion server.

A [Revive360](https://github.com/revive360) project: homebrew for the Xbox 360.

---


> **Privacy:** automatic error reports are on by default. After a crash or a failed start, on the next launch the launcher sends version, console model/board, screen, error and up to 300 sanitized log lines to `tube360.hypermind.space`. IPs, video IDs, Cast names and tokens are removed before upload. Turn off in **Settings → Error reports** or create `no-error-reports.txt` beside `default.xex`. [Data, retention and scrubber source](docs/PRIVACY.md).

## What's new in 0.4.6

**Fixed in 0.4.6**

- **Videos that stopped around the first minute** ([#94](https://github.com/revive360/tube360/issues/94)): YouTube cuts some sessions after the first megabyte of a stream, and the player now opens a new session and carries on instead of stopping until you reopen the app
- **Media Remote buttons** ([#13](https://github.com/revive360/tube360/issues/13)): OK selects, Back and Title go back, Info opens the options, and Play, Pause, Stop, fast-forward, rewind, next, previous and volume act on the player. Thanks to arek0041-debug (Nextell_2077) and theholyjosh1 for the logs
- **YouTube Music in Europe** ([#90](https://github.com/revive360/tube360/issues/90)): it opens again instead of "No response from YouTube"
- **No connection** in the player and Shorts now says so and offers to try again, instead of blaming the chosen quality
- **"Saved on this console"** shows only when you save something yourself, not over and over while you watch

**New in 0.4.5**

The first release since 0.4.1. 0.4.2, 0.4.3 and 0.4.4 never shipped on their own, so this update brings all of them.

- **Miniplayer**: click the left stick (L3) in a video and it keeps playing in a small frame while you browse; L3 again to expand, R3 to close
- **Stats for nerds**: in the Quality panel (Y), resolution, codec, frames, dropped frames, buffer and network
- **Skip to the best moment**: when the community marked one (SponsorBlock), Y jumps there in the first seconds
- **Music speed** from 0.5x to 3x with the pitch unchanged, tracks that follow each other **with no gap**, optional **crossfade** and a Low quality that saves data
- **Podcasts tab** in Music: shows, episodes with their length, and an episode you stopped halfway picks up where it was
- **Smoother everywhere**: lists scroll by time with a soft start and stop, loading lists show placeholder cards, search shows the first results while you type, and the next video is ready before the current one ends
- **Stable volume** (on by default): loud videos and songs are turned down to a common level, quiet ones are never turned up
- **Guide button on 480i/480p**: it now opens over the app on CRT TVs and at 640x480 too (not yet confirmed on every setup)
- **Chatpad, USB keyboard and Media Remote** ([#85](https://github.com/revive360/tube360/issues/85), [#13](https://github.com/revive360/tube360/issues/13)): new, and not tried on a real console yet. If yours does nothing, send `tube360.log`
- **Channel pages** show views and upload date on every video, and **round avatars** are really round now
- **Opens faster**: the last Home and its thumbnails are saved on the drive and show up right away, even with no connection
- **Add to queue** from the View menu, your **private videos** play when you are signed in, and **Ambient light** and **Animated preview** in Settings → Video (both off by default)

**Also in this update (from 0.4.3)**

- **Comments, rebuilt** ([#87](https://github.com/revive360/tube360/issues/87)): beside the video, with replies, Top / Newest, and like or dislike when signed in
- **Home made for you**: signed in, "For you" starts with your own recommendations, and watched videos get a progress bar
- **4:3 TVs** ([#43](https://github.com/revive360/tube360/issues/43)): Settings → Video → Screen shape. If the picture still looks wide, turn off the TV's own "16:9 Enhanced", "Wide" or "Zoom" first
- **Synced lyrics in Music** ([#80](https://github.com/revive360/tube360/issues/80)), straight from YouTube Music
- **QWERTY search keyboard**, **Xbox 360 button icons**, the **Arabic keyboard in any language** (RB), **720p · 30 fps**, **cover art in Aurora**, **DeArrow titles** (off by default), **chapters** and a **seek preview**
- If the connection drops mid-video, the app reconnects and keeps going

**Fixed from your reports:** Shorts stopped loading after 10 to 15 videos; 720p was missing on 30 fps videos.

**Known issues, fixed in the next update:** a network failure in Shorts shows a video-quality warning instead of a connection one, and in some European countries Music can stop at "No response from YouTube" ([#90](https://github.com/revive360/tube360/issues/90)).

### Updating

From 0.3.2, 0.3.3 or 0.4.1: Settings → App updates, press A, then open the app again. The update replaces the app; the full ZIP/7z also brings the new launcher.

From 0.3.0 or 0.3.1: copy the whole new `Tube360` folder over the old one **once**. Your sign in and settings stay. From then on, updates come from Settings → App updates.

Everything else is in the [CHANGELOG](CHANGELOG.md).

## Tested on, and not tested yet

Everything was tested on the author's Xbox 360 E (Corona board) with BadUpdate. I don't own the other models, so this table also counts what users confirmed:

| Console | Status |
|---|---|
| 360 E and Slim (Corona, Winchester) | Tested on a 360 E. Runs the native video mode |
| Slim S (Trinity) | Confirmed by a user (RGH). Runs the safer video mode |
| Fat (Xenon, Zephyr, Falcon, Jasper) | Jasper confirmed by a user (BadUpdate, CRT at 480i). Xenon, Zephyr and Falcon not confirmed yet. Runs the safer video mode |
| RGH, JTAG, ABadAvatar | RGH confirmed by a user on a Slim Trinity, ABadAvatar by a user on a Corona. JTAG not confirmed yet |
| CRT TVs at 480i | Confirmed by a user on a Fat Jasper. Pick Fill (crop) in Settings to drop the black frame around 4:3 videos |
| HDMI to VGA adapter at 720p | Crash right after the Vulkan logo fixed in 0.4.1 ([#7](https://github.com/revive360/tube360/issues/7)), waiting for a user to confirm it on real hardware. With the dashboard at the monitor's own resolution it opens, at 640x480 |

`video-driver.txt` accepts `auto`, `safe` or `native` if you want to force a mode. [Board detection and simulation](docs/BOARD-SIMULATION.md)

### Something broke? Send the logs

1. Right after the crash or freeze, **before opening the app again**, open the `Tube360` folder over FTP. Some logs are overwritten on every launch.
2. Grab `startup.log`, `launcher.log` and every `boot-*.log`.
3. Open an [issue](https://github.com/revive360/tube360/issues) with them, your console model, exploit (BadUpdate, RGH, JTAG or ABadAvatar) and video output (HDMI, component or VGA, and 480/720/1080). A photo of the error screen helps too.

> [!WARNING]
> Never send `yt-console-account.json` or any account, cookie or pairing file. Logs include local paths and the console clock, so take a look before posting. [How to read the startup logs](docs/STARTUP-DIAGNOSTICS.md)

## Highlights

| | |
|---|---|
| 🎮 **100% on Xbox, no Xbox Live** | Install, browse and watch on the console itself. No running PC, Xbox Live login or Xbox Live subscription required. |
| 👤 **Your account on the TV** | Sign in with a TV code; recommendations, subscriptions, history/resume, Watch later, account playlists, likes and dislikes. Tokens stay on the console. |
| 🎞️ **Playback and audio choices** | Adaptive Automatic, 720p60 and 1080p30 profiles, plus fixed 480p/360p/240p/144p sources. Settings and the player's Y menu offer available H.264 qualities during playback; manual choices warn under load and keep their source. 480/720p/1080p output and original/dubbed audio are separate choices. |
| 🔴 **Captions and live** | VOD caption selection, seeking, live-edge action and autoplay. Live captions are not supported yet. |
| 🔊 **Google Nest / Google Cast speaker** | The console sends the selected YouTube audio URL directly to the speaker and follows its clock. No PC or Bluetooth pairing needed. Direct live streams currently use TV sound. |
| 📱 **Official YouTube phone app** | Pair with a TV code or find Tube360 on the local network. Play, pause, seek, volume and queues use the native Xbox receiver. |
| ⏭️ **SponsorBlock** | Skip sponsors, self promotion and subscription reminders with a button or automatically. Segments come from the SponsorBlock community and can be wrong. |
| 🏹 **DeArrow titles** (off by default) | Settings → DeArrow titles swaps clickbait video titles for the ones the DeArrow community wrote. Read-only; the original shows wherever there is no community title. |
| 🕒 **Watch later without an account** | Save videos and pick up where you stopped, stored on the console. |
| 💬 **Comments and dislike counts** | Read and scroll comments while the video plays. Estimated dislike counts from Return YouTube Dislike are labeled as estimates. |
| ⏩ **0.25×–2× and repeat** | Eight speeds preserve voice pitch; repeat the current video from the player. Changed speed uses TV sound; the sleep timer takes priority over repeat. |
| 📺 **CRT TVs and text size** | 480 output in 4:3, safe margins and Text size (Normal, Large, Larger). Fit with letterboxing or fill by cropping; text size is also available in HD. 480i/480p follows the Xbox dashboard; if the picture comes out stretched, Screen shape (Auto, 16:9, 4:3) corrects it. |
| 🔐 **Signed automatic updates** | Ed25519-verified YouTube rules at startup and periodically on Home, with automatic fallback. When YouTube changes something, a new signed rule file fixes every console without a new version. |
| 🌙 **Sleep timer** | 15 minutes to 2 hours, or end of video. A warning 60 s before (A adds 15 min, B cancels) while the volume fades, then the console turns itself off. |
| 🏷️ **Members-only badge** | Identifies channel members-only videos while browsing. Members-only videos and lives play for members through the TV account; a badge does not unlock paid content. |
| 🎵 **Music** | The rebuilt YouTube Music: Home with moods and mixes, Explore, Library, Now playing with seek, like, repeat and shuffle, Song ↔ Video, and search with filters. Account Music with a TV-client alternative when the web client refuses the TV grant; public browsing remains available. [Details and limits](docs/MUSIC-ACCOUNT.md). |
| 🎬 **Shorts player** | Vertical player with up/down to the next Short, like, dislike, comments and the channel. |
| 📱 **Phone as a remote** | A page on your local Wi-Fi: pair with a code shown on the TV, then search, pause and set the volume. No app on the phone. |
| 🧭 **Channels and library** | Channel videos, live streams and playlists, subscription actions, round channel avatars and library artwork. |
| 📡 **Unreliable networks** | Resumes interrupted connections and switches to a lighter quality when needed. |
| ⚡ **YouTube straight to the Xbox** | HTTPS to YouTube, original H.264 video and AAC audio decoded locally with FFmpeg. No real-time PC conversion in normal use. |
| 🛠️ **Native app** | C++20, Vulkan through [vulkan4xenon](https://github.com/xenosworks/vulkan4xenon), SDL3 and full gamepad navigation. Its own Aurora title ID: `0x58545542`. |
| ⚙️ **Settings on the TV** | English/Portuguese/Spanish/Arabic, 2 columns in 4:3, 3/4 in HD, quality, output size, sound, sync and captions. Xbox One / Series or Xbox 360 button prompts. |

## Screenshots

New in 0.4.5:

| **Miniplayer over the Home** | **Stats for nerds** |
|---|---|
| ![A video keeps playing in a small frame over the Home](docs/img/miniplayer.jpg) | ![Stats for nerds panel over the player](docs/img/stats.jpg) |
| **Music: playback speed** | **Music: Podcasts tab** |
| ![Music Now playing with the speed panel open](docs/img/music-speed.jpg) | ![Music, Podcasts tab with popular shows and episodes](docs/img/podcasts.jpg) |
| **Results while you type** | **Placeholder cards while loading** |
| ![Search showing video results while typing](docs/img/search-instant.jpg) | ![Home with grey placeholder cards while it loads](docs/img/home-loading.jpg) |
| **Round avatars in search** | **Channel cards with views and dates** |
| ![Search with a channel result and its round avatar](docs/img/search-avatar.jpg) | ![Channel page grid with views and upload age on each card](docs/img/channel-cards.jpg) |

| Home | Watch screen: Up next, From the channel, Related |
|---|---|
| ![Home](docs/img/home.jpg) | ![Watch screen: Up next, From the channel, Related](docs/img/watch-next.jpg) |
| **Player** | **Shorts player** |
| ![Player](docs/img/player.jpg) | ![Shorts player](docs/img/shorts.jpg) |
| **Channel page (NASA)** | **Search results with a channel result** |
| ![Channel page (NASA)](docs/img/channel.jpg) | ![Search results with a channel result](docs/img/search-results.jpg) |
| **Music Home** | **Music Explore** |
| ![Music Home](docs/img/music-home.jpg) | ![Music Explore](docs/img/music-explore.jpg) |
| **Music Now playing** | **Music search with the top result** |
| ![Music Now playing](docs/img/music-now.jpg) | ![Music search with the top result](docs/img/music-search.jpg) |
| **Library with Your videos** | **Text size: Larger** |
| ![Library with Your videos](docs/img/library.jpg) | ![Text size: Larger](docs/img/text-size.jpg) |
| **Settings in sections** | **"Exit Tube360?"** |
| ![Settings in sections](docs/img/settings.jpg) | !["Exit Tube360?"](docs/img/exit.jpg) |

| **Comments with the replies open** | **Synced lyrics in Music** |
|---|---|
| ![Comments panel beside the video, with the replies to a comment open (fictional comments)](docs/img/comments-replies.jpg) | ![Music Now playing with the line being sung highlighted](docs/img/lyrics.jpg) |
| **Home with the watched bar on videos already seen** | **Screen shape: 4:3, at 640×480** |
| ![Home on For you, with a watched-progress bar on the cards](docs/img/home-watched.jpg) | ![Settings, Video, Screen shape set to 4:3](docs/img/screen-shape.jpg) |
| **Xbox 360 button icons** | **QWERTY search keyboard** |
| ![Music Now playing with the Xbox 360 button icons](docs/img/icons-360.jpg) | ![Search with the QWERTY keyboard](docs/img/keyboard-qwerty.jpg) |

| **Screen shape in HD (the row is greyed out: it only applies to 480 outputs)** |
|---|
| ![Settings, Video, Screen shape greyed out at 1280×720](docs/img/screen-shape-hd.jpg) |

| **Phone remote: the phone page beside the TV** |
|---|
| ![Phone remote: the phone page beside the TV](docs/img/phone-remote.jpg) |

<sub>The 0.4.5 images were captured from the 0.4.5 desktop app with public YouTube data and no sign-in. The comments, lyrics, Home bar, Screen shape, button icons and QWERTY images were captured from the 0.4.3 desktop app and the others from the 0.4.1 one, in console mode, with the same app code, rendered on the PC (layout, not Xbox frame rate). A fictional Demo account runs on recorded fixtures. In all of them the public channels, videos, covers and Music pages are real YouTube data fetched once and cached; the Demo account's Home and the comment texts are fictional, and the lyrics shown are a public-domain hymn as YouTube Music provides them. The phone remote image places a real phone browser screenshot beside the TV capture. No personal account, token or phone was used, as documented in [capture provenance](docs/SCREENSHOTS.md). Captures do not measure Xbox performance.</sub>

---

## Why Tube360

Your Xbox 360 can still be the living-room TV. Tube360 brings your account, controller, live streams close to the live edge, original audio and a Cast speaker into one app. Launch its own title in Aurora and watch without keeping another computer on or signing in to Xbox Live.

720p60 and 1080p profiles give you more choices; actual frame rate and resolution depend on the video, network and console load. These adaptive profiles can lower quality to keep playing. Fixed 480p/360p/240p/144p choices retain their source and show a warning if it struggles. The YouTube integration is unofficial and may change.

## How it works

```mermaid
flowchart LR
    YT["YouTube / media CDN"] <-->|HTTPS| X["Xbox 360 · Tube360<br/>UI · account · Music · H.264/AAC"]
    P["YouTube phone app"] <-->|DIAL / lounge| X
    X -->|Cast v2 control| N["Nest / Google Cast speaker"]
    YT -->|selected audio URL| N
```

The normal path is native H.264/AAC playback. Automatic prefers detail up to 1080p (on SD output, 480i/480p/576i, it stops at 480p: a sharper source would only be scaled down), while the 720p60 profile favors frame rate and 1080p30 limits source selection to 30 fps. A profile is a preference, not a guarantee of sustained 60 fps: the player can reduce presentation to 30 fps and choose a lighter direct rendition. 720p30 is the console target; performance still needs checking on your console and content.

Choose fixed 480p, 360p, 240p or 144p in Settings or press Y during video playback to open Quality. The video menu lists only direct H.264/AAC choices offered by that video. Manual selection keeps the exact source height, position and pause state; sustained pressure shows a message instead of changing quality. An unavailable saved quality reports an error and Y opens the available choices. Return to Automatic to resume the adaptive ladder. Without an active video, Settings saves a default from all seven choices.

Native **1080p30** now uses the measured Xenon VMX kernels, six FRAME workers on `0,2,4,1,3,5` and a larger bounded frame queue. Known H.264 1080p sources up to 30.1 fps omit the deblocking filter; smaller, unknown-rate and higher-rate sources keep it. Set `h264_loop_filter=full` in `settings.txt` and restart to retain full filtering at 1080p too, at a possible throughput cost. The isolated decoder measured 22.57 ms/frame; integrated playback with UI, sound and network passed the owner’s Xbox check on 2026-11-25. Source decoding also works with 720p output; **native 1080p output requires HDMI and 1080p progressive in the Xbox dashboard**. At 720p dashboard output the app downscales, which can show aliasing in fast motion. See the [final console results](docs/CONSOLE-032-FINAL.md).

[Architecture and qualification](docs/STANDALONE.md).

## Requirements

- Xbox 360 that runs unsigned code: **BadUpdate** (tested with XeUnshackle), **RGH** or **JTAG**.
- Aurora, FSD or XeXMenu to launch `.xex` files; writable storage for settings, account and Cast identity files.
- Internet access on the console and a correct console date/time for HTTPS. Wired networking is preferable for high-bitrate sources; original streams have variable bandwidth requirements.
- For a Nest: a configured Google Cast speaker with internet access, reachable from the Xbox on the same LAN. For phone discovery: phone and Xbox on the same LAN with multicast allowed.
- For native 1080p output: HDMI and **1080p progressive selected in the Xbox dashboard**. Selecting 1080p in Tube360 does not change HDMI timings; unsupported dashboard modes retain a 720p framebuffer.

## Install in 3 steps

### 1. Copy the app folder

Download the ZIP or .7z from [Releases](https://github.com/revive360/tube360/releases), extract it and copy the whole `Tube360` folder to `Hdd1:\Games\Tube360\` or `Usb0:\Apps\Tube360\`. Keep `default.xex` (launcher), `tube360.xex` (app), the four `noto-sans-arabic-*.ttf` fonts and the license notices together. The `inter-*.ttf` fonts are optional: the app carries a copy and uses the files beside it first. `.example.txt` files remain inactive until renamed.

### 2. Launch from Aurora, FSD or XeXMenu

Add the folder to Aurora’s scan paths and rescan, or open `default.xex` in the file manager. Tube360 has its own title ID: `0x58545542`.

### 3. Pick a video and watch

Connect Xbox to the internet, check its date and time, and browse with your controller. Xbox Live is not required. Search and public videos work without sign-in; your account below is optional.

### YouTube account (optional)

Open **Settings → YouTube account → A**. In a browser on your phone or computer, open the URL shown on the TV (normally [google.com/device](https://www.google.com/device)), enter the displayed code and approve your account. Return to Tube360 for the connected account. No password is entered on the Xbox; a phone is optional for playback.

The local grant is saved in `yt-console-account.json` beside the XEX. Use the app's sign-out action before sharing the folder; never include this file, Cast identities, logs or ownership journals in a release. A TV grant does not guarantee access to every video or every Music endpoint.

> I use it every day with my Premium account, with no warning so far. It is an unofficial client and things can change; use a secondary account if you prefer.

The token stays only on the console, beside the XEX. It is not sent to this website or a Tube360 service. Never share the folder with a saved session.

### Google Nest / Cast speaker (optional)

Find the speaker's IP in **Google Home → device → Settings → Device information** (look for network/IP details), or in your router's connected-device/DHCP list. Menu names vary by Home version. A DHCP reservation keeps the address from changing.

Copy `nest.example.txt` to `nest.txt`, replace the address and keep the two-line layout:

```text
192.0.2.20 8009
Google Cast speaker
```

`192.0.2.20` is a documentation address: replace it with the speaker's actual local IP. The first line is **host, space, port** (8009 if omitted); the second is the display name, which can contain spaces. These first two lines must contain the values, not comments. Then choose **Settings → Sound → Speaker**, or use **X** in the player.

The speaker downloads audio from YouTube itself. It needs its own internet connection as well as working Wi-Fi between the speaker and console. Brief Wi-Fi drops are tolerated, but TV fallback waits for confirmed speaker silence, so an outage can cause a silent interval. **Press B back to browsing before closing the app**, letting STOP reach the speaker. Forced exits or lost Wi-Fi can leave direct audio playing.

### Send from your phone (optional)

Open Tube360's **Phone** panel. In the official YouTube phone app, use **Settings → Watch on TV → Enter TV code** and enter the code from that panel. This is a separate code from account sign-in. On networks with discovery enabled, Tube360 also appears in the Cast menu as `YouTube 360`. No Node receiver is needed in console mode.

### Signed updates

**Settings → App updates** shows the installed version, candidate and download size. **A Update** downloads and verifies Ed25519/SHA-256; **B** goes back or cancels. Home also announces new versions with a note pointing to **Settings → System** (it has no button of its own); **Menu** checks again inside the panel. Reopen **default.xex** to install; the next launch restores the previous app if startup is not confirmed.

**Upgrading from v0.3.0/v0.3.1:** close the app, keep the old folder as a backup, then copy the new complete folder one last time. Keep `default.xex`, `tube360.xex` and the four `noto-sans-arabic-*.ttf` fonts together (the `inter-*.ttf` fonts are optional); preserve your settings/account files if desired, but leave old update journals/candidates behind. Later app updates arrive from inside the app. Allow free space for the installed app, candidate and backup. [Details and recovery](docs/UPDATES.md).

Arabic is available in **Settings → Language** (`lang=ar`). Arabic video titles work in every interface language. Text blocks read right to left; menus and controller directions keep their positions. RB switches the Arabic search keyboard to Latin. Copy the complete folder once when upgrading to add the Noto fonts; executable-only updates cannot add missing font files. Font sources, licenses, memory costs and current limits are in [Arabic text](docs/ARABIC.md).

## Controls

Button prompts use the Xbox One / Series style by default (Menu / View are Start / Back on a 360 controller); **Settings → Screen and language → Button icons** switches to the Xbox 360 style.

| Where | Button | Action |
|---|---|---|
| Home / browsing | A · X · Y | Open / watch · Watch later · Search |
| | D-pad left from first column | Side menu |
| | View | Card actions: channel, Watch later or radio (View is the options button on every screen; Menu pauses where something plays, searches on the keyboard and checks again in the update panel) |
| | B | Back one page |
| Search keyboard | A · X · Y · Menu | Type · Delete · Space · Search |
| | Chatpad or USB keyboard | Type letters, numbers, symbols and accents; Backspace deletes; Enter searches (or opens the highlighted suggestion); Esc goes back. Settings → Screen and language → Search keyboard switches the on-screen keys between ABC and QWERTY |
| Search / results | LB | Filters; A applies, B discards changes |
| Search keyboard | Right past the last key · Up / Down · A | Suggestions and recent searches · Choose · Search now |
| Player | A / Menu | Pause / resume (A activates the focused option when a panel is open) |
| | Direction with hidden bar | Reveal timeline |
| | Left / Right on timeline | −10 s / +10 s |
| | Down from timeline · Up from icon row | Options below the timeline · Return to timeline |
| | Left / Right, then A | Select / activate an icon: captions, quality, sound, timer, audio, like, dislike, channel or live edge |
| | LB / RB | Previous / next video |
| | Y · X | SponsorBlock skip/undo or Quality menu · Watch later |
| | LT / RT | Hold to rewind / fast-forward; accelerates, release to seek |
| | B | Close one level at a time, then leave the video |
| | View | Show / hide the options row (Menu pauses, so View took its old job) |
| Music Now playing | LB / RB · LT / RT | Previous / next track · Up next, Lyrics and Related tabs |
| | B | Stop and clear queue; return to source page |
| Settings | Up / Down · Left / Right · A / B | Choose row · Change value · Open / Back |
| Up next | A / B | Play now / Cancel |
| Sleep warning | A / B | +15 min / Cancel |

## Configuration

Use Settings on the TV; values are saved beside the XEX in `settings.txt`. The packaged [examples](docs/RELEASE.md) explain the editable keys.

**Settings → SponsorBlock** offers **Off**, **Skip button (default)** and **Skip automatically**.
During a marked segment, **Y** skips to its end. Automatic mode shows **Sponsor skipped · Y Go back**
for six seconds after the seek; returning plays that segment without skipping it again during this opening.
Outside that action, Y opens Quality; A applies a choice and B closes the menu. Sponsors, self-promotion and subscription reminders are
enabled; intros/outros are preserved. Marks appear on the timeline. Community submissions may be wrong.
The same player seek works with phone Cast and Nest sound. Live streams and audio-only Music are excluded.
The optional `sponsorblock=off|button|auto` setting is saved with the other preferences.

Segments: [SponsorBlock, sponsor.ajay.app](https://sponsor.ajay.app/), by the SponsorBlock community,
licensed under [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/).
Tube360 uses the public API in this noncommercial project; these data have a separate license from the
app code. Requests contain only four hexadecimal characters of the video ID's SHA-256; matching happens
locally, with a bounded session cache. Unavailable data silently leave playback unchanged.
Lookup runs alongside player resolution without a playback startup wait. On Xbox its worker temporarily
uses priority +3 on HW5, above the decoder/background workers; its previous priority is restored after the
request. One recovery attempt may run after three seconds from selection, even before the first frame.

**Settings → DeArrow titles** (off by default; `dearrow=on|off` in `settings.txt`) shows the title the DeArrow community
wrote instead of the original on cards, search results, the watch screen, comments and Shorts. It is read-only (the app
never submits or votes), changes only what is drawn (history and the library keep the original title), and the original
stays wherever the community has nothing or the title is not trusted (negative votes without a moderator lock). Covers are
not replaced: the DeArrow cover service returns WebP and takes the full video ID, and this app decodes neither.
Requests are `GET https://sponsor.ajay.app/api/branding/<4 hex>`: only four hexadecimal characters of the video ID's
SHA-256 leave the console, with no account, token or cookie of ours (the connection's in-memory cookie jar, if the server sets any, is gone when the app closes) and only the generic `User-Agent: Tube360/1.0` header, the same on every console; the answer covers every video under that prefix and matching
happens locally. One worker asks one prefix at a time, only for cards on screen, with a cache, retries and a pause when
the network is down; the screen never waits for it. Titles: [DeArrow, sponsor.ajay.app](https://sponsor.ajay.app/), by the
DeArrow community under [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/) (see `THIRD_PARTY.md`).

| File | Purpose |
|---|---|
| `settings.txt` | `lang=en\|pt\|es\|ar`, `cols=3\|4`, legacy `quality=720\|480\|360`, `sound=tv\|nest`, `sync_ms`, `sponsorblock=off\|button\|auto`, `dearrow=on\|off` (default off), `video_mode=auto\|720p60\|1080p30\|480p\|360p\|240p\|144p`, `output_height=480\|720\|1080`, `text_size=0\|1\|2` (Normal, Large, Larger; the old `large_text=on` means Large), `video_fit=fit\|fill`, `h264_loop_filter=auto\|full`, `audio_preference=original\|interface`, `error_reports=on\|off` (default on), captions and timer target. |
| `nest.txt` | Speaker host and optional port on line 1; display name on line 2. |
| `marca.txt` | Optional custom name on line 1 and `retangulo` on line 2. |
| `net_log.txt` | Optional debug UDP destination (`<PC-IP> <port>`). Keep it private. |

Legacy `quality.txt` / `audio.txt` are read when `settings.txt` is absent. Original audio is preferred even when YouTube marks an automatic dub as default. Interface-language audio falls back to original if unavailable. Output size is separate from source quality.

## Building from source

Official builds come only from this repo's [Releases](https://github.com/revive360/tube360/releases), built by CI. The part that talks to YouTube (`client/src/yt`) lives in a private core, so a clone of this repo does not build on its own: without the core, the configure step stops with a message saying so (`client/core-check.cmake`). Maintainers with access attach it with `tools/init-core.sh <core clone>`.

**Swapping FFmpeg or fribidi (LGPL):** every release ships `tube360-relink.tar.gz` with the prebuilt app objects, the FFmpeg and other libraries it links, the exact link commands (`commands.json`) and `relink.py`. Rebuild your own FFmpeg or fribidi and relink the app with them; no core source is needed. Steps are in the kit's `README.txt` and in [docs/RELEASE.md](docs/RELEASE.md).

## Project layout

```text
client/          native Xbox/PC app: UI, player, account screens, Music, Cast (the YouTube core is private)
bench/, tests/   isolated fixtures and performance checks
docs/            architecture, protocol, build and release instructions
tools/           builds and packaging
```

## Limitations & troubleshooting

- Phone casting: pair with the TV code from the **Phone** panel (YouTube app → Settings → Watch on TV → Enter TV code). The console does not show up by itself in the phone's cast list yet, because it cannot join the network's discovery group. If another receiver on your network uses the same name, the phone may cast to it instead.
- YouTube is an unofficial integration and can change or block clients. Age/region restrictions, DRM and paid content are not bypassed; account sign-in does not guarantee media access. Reload a failed feed or retry later.
- 720p60/1080p30 are source profiles. The Xbox may lower rate or resolution under load. Check the actual player status; native 1080p needs the dashboard HDMI mode described above. No promise of 1080p60, HDR, VP9 or AV1 decoding.
- Music tries the TV music catalogue with the existing grant before falling back to clearly labeled public browsing; account Music was validated on the owner’s Xbox on November 25, 2026; Music/TV recommendation parity is not guaranteed. [Music account behavior](docs/MUSIC-ACCOUNT.md). Lyrics are optional; synced lyrics (the line being sung is highlighted) are on by default and come from YouTube Music itself: when you open the Lyrics tab the console asks YouTube Music for the song's lyrics with the Android Music app's public identity, with no sign-in and no cookie, and nothing goes to any other server. Turn it off in **Settings → Sound → Synced lyrics**. Live captions and direct live Nest audio are not implemented; live uses TV sound.
- Empty text or app exits at startup: copy the whole folder again (both `.xex` files). The Inter interface fonts are built into `tube360.xex` (the TTF files beside it, when present, are used first); the Arabic interface still needs the four `noto-sans-arabic-*.ttf` beside it. HTTPS failures: check the console clock and internet/DNS access.
- Speaker unavailable or silent: check its IP, internet access and Wi-Fi; disable guest/client isolation between Xbox and speaker, then retry X. Do not use Bluetooth pairing. A missing silence confirmation can delay TV sound.
- Speaker still playing after exit: reconnect its Wi-Fi and reopen Tube360 so its saved pending STOP can complete, or stop Cast in Google Home. Press B to leave playback before closing the app; shutdown waits up to five seconds but cannot stop an unreachable speaker.
- Phone cannot find Tube360: use the Phone panel's TV code; allow local discovery and check that both devices can reach YouTube. Keep account and Cast pairing codes separate.
- Xbox won't turn off the TV: the console has no HDMI-CEC; use your TV's no-signal power-off option. Console mode cannot turn off an unrelated PC.

## Roadmap

Next up:

- [ ] Xbox 360 Media Remote: confirming the Back key and the new mapping, and the chatpad, on real consoles ([#13](https://github.com/revive360/tube360/issues/13), [#85](https://github.com/revive360/tube360/issues/85), help wanted)
- [ ] Live streams with less delay and Nest sound on lives ([#44](https://github.com/revive360/tube360/issues/44))
- [ ] Channel banner loading late ([#25](https://github.com/revive360/tube360/issues/25))
- [ ] Physical tests on Fat consoles, with the logs you send
- [ ] Arabic reviewed by a native speaker

Later:

- [ ] DeArrow thumbnails (titles shipped in 0.4.3)
- [ ] The console listed by itself in the phone's cast list
- [ ] Automatic speaker discovery
- [ ] Your own YouTube Music recommendations with a Premium account

Done in 0.4.5: miniplayer, stats for nerds, best moment, Music speed, gapless tracks and crossfade, Podcasts, smoother lists and instant search, stable volume, Guide on 480, chatpad/keyboard/remote input (to be confirmed), channel metadata, round avatars, faster start with a saved Home, queue and private videos. Also in 0.4.5, from 0.4.3: comments with replies and votes, Home made for you, 4:3 Screen shape, synced lyrics, QWERTY and chatpad, Xbox 360 button icons, Aurora cover art and DeArrow titles. Done in 0.4.1: YouTube Music rebuilt, Shorts player, watch screen rows, phone remote, members-only playback, text size and Your videos. [CHANGELOG.md](CHANGELOG.md) records every delivery.

## AI and verification

**AI-assisted, reviewed and tested on a real console.** AI helps with development; decisions and review are human. Fat board families still have no physical acceptance test; Arabic still needs native-speaker review.

**VirusTotal (0.3.2):** [zip](https://www.virustotal.com/gui/file/a27f8cdc408194523e6f8813cac92f00c8f5e439c3f416349c198b8da2c6e53f) 0/63 · [default.xex](https://www.virustotal.com/gui/file/c710cfc83c4c6a47fa380d99dd1b9aee5110cf339c69dde6e16569d8f8793bde) 0/57 · [tube360.xex](https://www.virustotal.com/gui/file/7ca9fa0e387392494453a75d94869afd0513d1e4126f7274d8e314d4bb2694c7) 0/60. VirusTotal does not open a zip this size, so both executables were scanned on their own. Package hashes accompany the release files.

## Revive360

Tube360 lives in the [Revive360](https://github.com/revive360) organization, a home for open source Xbox 360 homebrew. It moved from `PedroHenrique0713/tube360` on 2026-11-25; old links redirect. [What the move means for older apps](docs/REPOSITORY-TRANSFER.md).

**Risk notice:** Homebrew can lead to an Xbox Live account/console ban, data loss or console damage. Use at your own risk. Revive360 is independent of Microsoft. Software is **as is** under its license; no badge or review guarantees safety, service access or compatibility.

**Privacy:** optional error reports are on by default; [see what is sent and how to disable them](docs/PRIVACY.md). Sign-in credentials and tokens stay on your console; never include them manually in issues or logs.

**Responsibility:** Owner: [@PedroHenrique0713](https://github.com/PedroHenrique0713). License: PolyForm Strict 1.0.0 ([LICENSE](LICENSE)); versions up to v0.4.1 were also released under MIT. Membership is not certification. Security: repository **Security → Report a vulnerability**. Bugs and ideas: [issues](https://github.com/revive360/tube360/issues).

## Credits & license

Tube360 is source-available under the PolyForm Strict License 1.0.0: you can read the code and use it for noncommercial purposes, but you can't redistribute it, modify it or build on it. Versions up to v0.4.1 were also released under MIT, and copies of those keep that grant. The YouTube core is private, so official builds come only from this repo's releases and tube360.hypermind.space. You're welcome to share the unmodified release packages with credit and a link back here. Modified versions and copies can't use the Tube360 name or logo. Full terms in [LICENSE](LICENSE). Third-party parts and their licenses are listed in [THIRD_PARTY.md](THIRD_PARTY.md). Thanks to **FFmpeg** and the **xsdk / vulkan4xenon / SDL-xenon** projects, which made modern homebrew on the 360 possible.

Built by [@PedroHenrique0713](https://github.com/PedroHenrique0713).

> [!IMPORTANT]
> Tube360 is an independent project. It is not affiliated with, endorsed by, or sponsored by Google, YouTube or Microsoft. "YouTube" and "Xbox" are trademarks of their owners. Use it for personal use, at your own risk, and respect the terms of the services you connect to.

<p align="center"><b>Found it useful? A ⭐ on the repo is the best thank-you.</b></p>
