# Changelog

## [0.4.6] — 2026-12-21

A fix release for 0.4.5.

- Videos that stopped around the first minute, or right away in 720p, until the app was reopened ([#94](https://github.com/revive360/tube360/issues/94)): YouTube cuts some sessions after the first megabyte of every stream, and the app kept renewing the link on that same session. When the stream is refused now, the player opens a new session (up to twice per video) and goes on from where it stopped.
- Xbox 360 Media Remote ([#13](https://github.com/revive360/tube360/issues/13)): OK selects (it reached the app as Start and opened the menu), Back and Title go back, Info opens the options. Play and Pause toggle pause, Stop leaves the video or closes the panel on top of it, fast-forward and rewind seek like the triggers (a tap jumps 10 s, holding speeds up), next and previous act like the bumpers, and Vol+ and Vol- change the app volume. Display, Mute and the digits do nothing yet. The Back key's code is inferred, since it never showed up in a log: if Back does nothing on your remote, attach `tube360.log` to #13. Thanks to arek0041-debug (Nextell_2077) for the log with every key and to theholyjosh1 for testing.
- YouTube Music in the European Union ([#90](https://github.com/revive360/tube360/issues/90)): Music answered "No response from YouTube" because YouTube sent the app to its cookie consent page first. The app now sends the same consent answer that yt-dlp and ytmusicapi send without an account, so Music opens again. If it still fails, the log line says `codigo=consent_required`.
- Player and Shorts: when the network drops, the notice now says there is no connection and offers to try again, instead of saying the chosen quality is not available. A Short that does not have the quality you picked plays in the nearest one, with no notice.
- "Saved on this console" no longer pops up at the top while you watch without an account. It shows only when you save something yourself (Watch later, clearing the history or the list); a save that fails still warns you.

## [0.4.5] — 2026-12-18

The first release since 0.4.1. Versions 0.4.2, 0.4.3 and 0.4.4 were never released on their own, so this entry covers everything since 0.4.1: the 0.4.4 and 0.4.5 work first, then what was ready for 0.4.3.

### Player

- Miniplayer: click the left stick (L3) in a video to keep it playing in a small frame while you browse; L3 expands it again, R3 closes it, Menu pauses. The frame and its button hints always stay inside the safe area (SD, large text and Arabic included), and when the video ends it expands back to the full player.
- Stats for nerds: Quality panel, Y. Resolution, codec, frame rates, dropped frames, buffer, bandwidth and client, also written to the log. Values with no measurement yet show "-".
- Skip to the best moment (SponsorBlock highlight): a mark on the bar and Y in the first seconds, when the community marked one.
- Ambient light on the bars around Shorts and letterboxed video: Settings, Video; off by default.
- Animated card preview: after 1.5 s on a card, the video's storyboard plays on its thumbnail (Settings, Video; not while a video plays).

### Music and podcasts

- Music: **Speed** from 0.5x to 3x (0.5, 0.8, 1, 1.2, 1.5, 1.8, 2, 2.5, 3), with the pitch unchanged. A new button next to Sound in Now playing opens the panel; the progress bar and the synced lyrics follow the speed. The speed is kept between tracks and restarts and is separate from the video speed (a podcast at 2x does not leave the next video at 2x). With the TV speaker selected it plays on the TV (the speaker does not follow the tempo). The eleven buttons of Now playing sit on two rows on every screen, so none touches another.
- Music: tracks in the queue now follow each other **with no silence in between**. The next track is prepared while the current one plays and its sound continues in the same stream.
- Settings, Sound: **Crossfade** (off by default, 0 to 8 seconds) melts one track into the next. It is never used in albums or in podcasts.
- Settings, Sound: **Music audio quality**: Automatic (as before) or Low (saves about half the data). There is no High: the 256 kbps format is Premium-only and Music asks for audio without an account.
- Music: new **Podcasts** tab (and a Podcasts shortcut in Library). Shows open as a page, episodes play as audio with their length, the speed applies to them, and an episode you stopped halfway resumes where it was (kept on this console, only when no account is connected). An episode's queue is the next episodes of the same show; at its end a podcast does not start a music radio. "Previous" starts the episode from the beginning.

### Smoother lists, search and next video

- Lists and grids now scroll by time instead of by frame, with a gentle start and stop, so they feel the same at 30 and 60 frames per second. This covers Home, search, channel, collections, Music, settings, the Music queue and the comments panel, and shelves and Shorts rows slide sideways too. Holding up or down speeds up after one second and again after two.
- Loading lists show grey placeholder cards with a soft shimmer, like YouTube on TV, instead of a spinner.
- Coming back to Home from a video, search or settings refreshes it quietly: no flash, and your place on the list is kept. With no connection the usual "No connection" warning shows for a few seconds (at most once every 30 seconds) and the saved list stays. It asks again only if the last request was at least 20 seconds ago (30 after a failure), and not at all while you are past the first page of the list.
- Search shows the first three video results while you type, after a short pause, from the on-screen keyboard or a chatpad. Press A on a result to play it. Older requests are dropped when you keep typing, and the results never take the focus away from a suggestion you have already selected.
- The next video (Up next, queue, autoplay) is prepared during the last 30 seconds of the current one: its player request is made and the start of its video and audio are fetched, so the switch does not wait for the network. It is cancelled if you leave the player, and it is skipped when repeat is on or a sleep timer will stop playback before the next video. On an SD output it prepares the same, lower-resolution stream that will actually play.

### Guide button and stable volume

- The Xbox Guide button now opens over the app on a 480i or 480p output too (CRT TVs, or the dashboard set to 640x480), where it used to do nothing. On HD it already worked and still works the same way. Not yet confirmed on every setup: 576 and 1080i outputs use the same path but have not been tried. If the Guide doesn't open on yours, the lines starting with `present:` and `guide:` in `tube360.log` show what happened.
- The sleep timer, **Quit** and closing the app wait for the Guide to close instead of leaving while it is open (leaving with the Guide open can freeze the console), for at most 5 minutes; after that they proceed anyway and the log says so.
- Stable volume (Settings → Sound, **on by default**, in videos and in Music): when the video has YouTube's own stable-volume audio track, that track plays; otherwise loud videos and songs are turned down to a common level using the level YouTube reports for the audio that is playing (the dubbed track you picked included). It only turns down what is louder than usual and never turns quiet ones up. Off never plays the stable-volume track and does not turn anything down. The level does not change when the picture quality steps; switching the setting while a video plays changes the level in small steps, and the track choice takes effect from the next video. Live streams that report no level, and the Nest speaker (which keeps its own volume, though it gets the same track), are not affected. The setting is saved as `stable_volume=on|off` and a missing or invalid value means on.

### Chatpad, USB keyboard and Media Remote (new, please report)

- Type on the search box with the Xbox 360 chatpad or a USB keyboard ([#85](https://github.com/revive360/tube360/issues/85)): letters, numbers, symbols and accents come from the key's own character, Backspace deletes, Enter searches (or opens the highlighted suggestion) and Esc goes back. Keys pressed outside the search are ignored, so a chatpad key never triggers anything else. The console has more than one way to read keys; the app tries them one at a time and keeps the first one that works. If the console ever freezes inside one, the next launch skips it (`input-skip.txt` lists what was skipped; delete it to try again).
- Xbox 360 Media Remote ([#13](https://github.com/revive360/tube360/issues/13)): the arrows, OK, Back, Start and the A/B/X/Y colour buttons drive the app. Play, Pause, Stop, Info, Display and the digits are not mapped yet; the log records what they send so they can be mapped next.
- Tested with the controller on the author's console. The chatpad, a USB keyboard and the Media Remote have not been tried on a real console yet. If one of them does nothing, attach `tube360.log` (the lines starting with `input:`) to #85 or #13.

### Channel pages and avatars

- Channel page: every video card now shows its views and how long ago it was published, like the Home (Home, Videos, Live and Shorts tabs). The Playlists tab shows each playlist's video count. On a narrow column the age moves to the line below instead of being cut off. "From the channel" on the watch screen shows them too.
- Round avatars are now truly round and smooth on every output, SD included: the photo is cut to a circle with a soft edge when it loads, so it no longer depends on how the console's GPU draws the edge, and it is prepared at the size it is shown. A channel avatar in a grid is a circle, not a stretched pill, and its focus ring is round. Applies to search, the channel header, Music artists and the account photo.

### Faster start

- Opens faster on a slow drive: the startup log used to force a disk write on every display and GPU line, including the dozens of repeated display register writes. Now only the first `begin` of each display/GPU step is written at once; the rest follow within a quarter of a second. A crash or freeze still leaves the last step in the log.
- The Home loads while the app is still getting ready: the sign-in check and the Home request start right after the graphics are up, in parallel with fonts, icons and audio, instead of after them.
- Signed in, the Home opens straight on your own feed instead of a generic one that was thrown away a moment later.
- The last Home is saved next to the app (`home-cache.txt`, only the first page, per account and language) and shown on the first frame while the new one loads; the new one replaces it in the background and keeps the video you had selected. Another account never sees it. If the drive is full the saving stops and the usual storage warning shows.
- Thumbnails are saved in `thumb-cache/` (up to 24 MB, oldest first out), so a video you saw before shows its picture without the network. Delete the folder or the file at any time; nothing else depends on them.
- With no connection, the app opens on the saved Home with a "no connection" warning (or the usual error screen if nothing is saved) instead of spinning forever, and it no longer keeps asking the network for the Home. A video you open with no connection shows its error after about 2 seconds instead of 10.
- A wrong console date no longer reads as "No connection": with a saved account the Home, the feed and the account check now say "Set the console date and time" (with the console clock), and a secure-connection or DNS failure keeps its own message. When the network comes back, Refresh tries it at once instead of repeating the old warning for 30 seconds, and a server refusal while renewing the sign-in shows "YouTube refused the request".
- Saved thumbnails older than 7 days appear right away from the disk, also for the cards you scroll to, and are renewed in the background one at a time, never ahead of a card that is still waiting for its picture.
- Saved thumbnails are checked when read: a damaged one is deleted and fetched again, and any older than 7 days is refreshed. A single failed save no longer turns the cache off; three in a row, or a full drive, do.
- Offline, the warning now says "No connection. Check your cable or Wi-Fi." (it said "Could not load this list"), including over the saved Home; Refresh and coming back to the Home after 30 seconds no longer wipe the saved Home when the network is still down; saved thumbnails older than 7 days are still shown when there is no network (and renewed when there is). Saved thumbnails now carry a checksum, so a half-written or damaged one is thrown away. A video opened with no connection shows its error after about 5 seconds.
- When the network replaces the saved Home, the rows are rebuilt from the new list (Shorts and shelves in the right place) instead of keeping the old layout.
- Home thumbnails arrive in one batch per frame instead of stopping the screen once or twice per picture, and the first screen fills up to four pictures per frame. While nothing is playing, the three thumbnail workers use three different CPU cores instead of one.

### Queue, your private videos and smaller fixes

- Menu (View) on a video, in Home, search, channel and every list: **Add to queue**. Queued videos play right after the one you are watching, before what YouTube suggests, and show up first in the watch screen's "Up next" tab; a queued video that can't play is skipped (only one that came from the queue). Pick it again to take the video out. The queue holds 50 and lives until you close the app.
- Your videos: private videos from your own channel now play: when the public player says a video is private or age-restricted and you are signed in, Tube360 asks again through your account (never without an account, and never after a "confirm you're not a bot" check). The cards show a **Private** or **Unlisted** badge on the thumbnail when YouTube says so.
- Videos that can't be played now say why: "This video is private" and "YouTube asks to confirm your age" are two different messages, instead of the same generic error, whatever the interface language.
- Quality change while watching: when the picture has to stop to switch to a lower quality, the sound now pauses with it and comes back with the first new frame, instead of playing on over a frozen image.
- Settings → Video → Quality: on a 480 screen the choices stay (720p · 60 fps, 1080p · 30 fps), and picking one now tells you "Your TV shows up to 480. This quality is scaled down on screen."
- Home, signed in: "Continue · On this console" and "Watch later · On this console" disappear while they are empty, and come back when you save something. The same for the two shortcuts in Library.
- Sound panel (watch screen and Music's Now playing): with no speaker set up, the speaker row is now **Find speakers** and opens the search right there.
- Shorts: a Short that is not 9:16 (4:3 or square) no longer gets covered by the action column and the hints, and on 4:3 screens the title gradient and the progress bar run to the real edge of the Short.

### 1080p60 groundwork (experimental)

- Groundwork for 1080p60, off by default and not used by the app yet: a faster way to decode 1080p above 30 fps (the same split as 1080p30, across six workers) and a cheaper shortcut for frames nothing else depends on, checked against the exact decode on three real clips. A bench on the console decides whether it ever turns on.

### Known issues, fixed in the next update

- A network failure while watching Shorts shows a warning about video quality instead of saying the connection failed.
- In some European countries Music can stop at "No response from YouTube" on its first request ([#90](https://github.com/revive360/tube360/issues/90)).

### From 0.4.3: added

- Chapters: press ↑ on the progress bar to see the video's chapters and jump to one. Chapter marks show on the bar.
- Seek preview: while you skip with LT/RT, a thumbnail shows where you'll land.
- If the connection drops in the middle of a video, Tube360 reconnects and picks up where it left off (up to 3 tries) before showing an error. Sign-in, robot-check and age errors go straight to the error card.
- A clear warning when the drive the app runs from is full or can't save, instead of failing silently. It only warns: settings, sign-in and the logs keep working as before.
- Comments, rebuilt ([#87](https://github.com/revive360/tube360/issues/87)): the panel opens beside the video, which keeps playing (a Short stays on the left, a normal video shrinks to 600×338). The list shows avatar, author, time, two lines of text, likes and replies; the focused comment grows. LB/RB switch between Top and Newest, A on the replies pill opens the replies in the same panel with the original on top, and B goes back to the same place. Signed in, the list, its replies and your votes come through the TV account, and you can like or dislike a comment (a refused vote goes back to what the account confirmed). Signed out, comments are read-only.
- Settings → Screen and language → Button icons: Xbox One / Series (default, drawn exactly as before) or Xbox 360 (A/B/X/Y in the controller colors, Back and Start, LB/RB bumpers, LT/RT triggers and a D-pad cross), on every hint row. Saved as `button_icons=series|360`.
- Search: RB swaps the on-screen keyboard to Arabic in any interface language (and back), not only with the app in Arabic. The hint names the keyboard it switches to.
- Home, signed in: "For you" opens on your own shelf first and pages through that shelf's own continuation (+10 per page, like the PC); the theme shelves come after it ends instead of being mixed into the middle.
- Watched-progress bar (4 px, full at 100%) on every video card: Home, Subscriptions, channel, search and the watch screen's shelf. It comes from this console's history, with or without an account, and, signed in, from the first pages of your account history, read in the background after the Home is up (at most 6 pages, 160 videos kept). The last 64 videos this console watched to the end (or past 95%, or stopped on YouTube's end screen, the last 20 seconds of a video of 20 seconds or more) are remembered in `local-library.json` (a new optional `finished` key; older builds ignore it), so their full bar survives a restart, signed in or not. Watched videos are marked, never hidden. A video you stopped on the end screen no longer shows under Continue watching. Shorts never get a bar (YouTube does not show one) and never take one of the 64 places. A damaged `finished` key is ignored on its own: Watch later and the history in the same file are kept.
- Aurora art: a few seconds after opening, the app puts its own cover, background and icon into Aurora's `Data\GameData\58545542_*` folders, replacing only a missing file or Aurora's 2048-byte placeholder, once. The art ships inside `tube360.xex`, so automatic updates carry it; `no-aurora-art.txt` beside `default.xex` turns it off. See `docs/AURORA-ART.md`.
- Quality menu: 720p · 30 fps. Videos at 30 fps only offered 1080p · 30 fps or 480p and below, because the only 720p choice was 720p · 60 fps.
- Search keyboard: **Settings → Screen and language → Search keyboard** switches the on-screen keys between ABC (default) and QWERTY, with the digits on the first row ([#85](https://github.com/revive360/tube360/issues/85)). Arabic keeps its own layout, and in Arabic the Latin keyboard that RB opens follows the option.
- Screen shape (Settings, Video: Auto, 16:9 or 4:3) for 480 outputs ([#43](https://github.com/revive360/tube360/issues/43)): on a 4:3 CRT whose picture came out stretched sideways (a 16:9 video looking 21:9) you can now tell the app how the screen really is; Auto keeps following the console. The Shorts player's button hints no longer run off the right edge of a 4:3 screen.
- Synced lyrics in Music ([#80](https://github.com/revive360/tube360/issues/80)): the Lyrics tab highlights the line being sung in a larger, brighter font and scrolls with the song; seeking and skipping move the highlight at once. Songs without a timed version keep plain text (now line by line, stanzas kept). The timed text comes from YouTube Music itself with no sign-in and no third party; **Settings → Sound → Synced lyrics** turns it off. Signed rules gain optional `lyrics*` keys (the client that asks for the timed text and a field mask that cuts each answer from ~630 KB to ~10–30 KB); rules signed for older apps stay valid.
- Settings → DeArrow titles (off by default): clickbait video titles are replaced by the ones the DeArrow community wrote, on cards, search, the watch screen, comments and Shorts; read-only, the original stays where the community has nothing. One request per prefix (`GET sponsor.ajay.app/api/branding/<4 hex of the video ID's SHA-256>`), never the full ID; covers are not replaced.

### From 0.4.3: changed

- License: Tube360 is now source-available under the PolyForm Strict License 1.0.0. The app stays free; copies of versions up to 0.4.1 keep their MIT license. The part that talks to YouTube is a private core; official builds come only from this repository's releases and tube360.hypermind.space.
- YouTube rules (the settings that keep playback working when YouTube changes something) now come sealed from tube360.hypermind.space, and only official builds can read them. The app manifest that announces new versions stays on the `rules` branch.
- Error reports are now accepted only from official builds.
- Less CPU per video frame at 480p and below on older consoles (Fat, Jasper, Falcon, Trinity): frames are no longer copied byte by byte.
- Videos start sooner: audio and video now load at the same time, and 1080p starts playing with a shorter buffer.
- Lighter at 1080p: the interface background comes from the GPU's clear color and anything fully covered by an opaque panel is no longer drawn. The player and Shorts go from about 4 full-screen layers per frame to about 1; other screens drop one. The picture is identical, pixel for pixel.

### From 0.4.3: fixed

- Shorts no longer stop after 10 to 15: the app asks YouTube for its own Shorts sequence in the background. If you press down before the next batch arrives, it waits with the spinner, and says so if the connection fails.
- Shorts on SD screens (4:3, and 480 widescreen or anamorphic): the Like, Dislike, Comments and Channel column no longer covers the side of the Short, and the button hints never cover it or run past the TV safe area, even with Larger text. On 4:3 the hints are smaller and white.
- Settings → Video → Screen shape is greyed out on HD outputs (it only acts at 480), and its help now says to turn off the TV's own 16:9 Enhanced, Wide or Zoom mode first ([#43](https://github.com/revive360/tube360/issues/43)).
- Synced lyrics give up after 10 s instead of 30 s and fall back to plain lyrics, so Music's Related and next track respond sooner on a slow connection.
- Home cards YouTube already sends part-watched resume at the real position and show their bar: the position was always read as 0 because the watched-progress overlay comes before the duration overlay.

## [0.4.1] — 2026-12-05

0.4.0 was never released on its own: this entry covers everything since 0.3.3.

### Added

- YouTube Music, rebuilt (#36, #37, #38, #39): Home with Listen again, quick picks, mixes and mood chips; Explore with new releases, charts and moods & genres; Library with songs, albums and artists; search with YouTube Music's own filters (Songs, Albums, Artists, Videos, Featured playlists) and the top result.
- Music Now playing like YouTube Music (#16, #17, #18, #19, #20): previous, seek, thumbs up/down, repeat and shuffle, a Song ↔ Video toggle that stays in Music, bigger song cards, and a queue you can scroll and jump through.
- Shorts player (#23): vertical, up/down to the next Short, with like, dislike, comments and the channel.
- Watch screen (#24): down opens Up next, From the channel and Related.
- Phone remote (#46): a page served on the local Wi-Fi pairs with a code shown on the TV, then searches, pauses and sets the volume. No app on the phone.
- Members-only videos and lives play for members through the TV account (#11).
- Home: a Live tab with the live streams of your subscriptions (#4); the signed-in Home uses YouTube's own chips and shelves (#35); views, upload date and duration on cards (#5, #8); a members-only line in YouTube's green (#14).
- Channel header with `@handle`, subscribers, video count, bio and verified badge; Home, Videos, Shorts, Live and Playlists tabs; Latest / Trending / Oldest (#26, #33).
- Search: channel results with avatar, plus date and description on video results (#34); Shorts and Channels filters.
- Verified check next to channel names (#32).
- Settings split into sections, navigated from the section column (#30); a sound panel with the video volume (#9).
- History grouped by day (#29).
- Your videos (#6): a fourth Library shortcut opens the uploads of the signed-in account. Signed rules gain an optional `myVideosId`; rules signed for older apps stay valid.
- Text size in Settings: Normal, Large and Larger (`text_size=0|1|2`), with a 19 px floor for text on the 720 canvas; the player's resolution badge (15 px) is the only exception. An old `large_text=on` loads as Large, and SD (480) output starts at Large.
- The power icon asks "Exit Tube360?" (A yes, B no) in English, Portuguese, Spanish and Arabic instead of closing on the first A.
- The four Inter fonts are carried inside `tube360.xex` as a fallback when the files beside it are missing. The Noto Sans Arabic files are still required beside the app for Arabic.
- Error reports say when the Xbox Guide was open; a session that ends with the Guide open is still sent, marked as such.

### Changed

- Thumbnails come from the HD source instead of 320×180 (#15).
- 1080p sources scale down to 720p with filter taps that follow the ratio, so the picture is smoother (#45).
- Menu (Start) pauses playback.
- One button map on every screen: View opens options (Menu now only pauses where something plays, searches on the keyboard and checks again in the update panel); LB RB are previous/next everywhere, including Music Now playing, where LT RT switch the Up next, Lyrics and Related tabs. Footer prompts follow the map.
- The player's icon row opens on the first button (play/pause) instead of the sleep timer. The sleep timer panel still says it turns off only the Xbox.
- Local lists read "Watch later · On this console" and "Continue · On this console" (and the equivalents in pt, es and ar).
- Playback failure cards name the cause (no connection, wrong clock, video no longer available, members only), offer A Try again where a retry can help and B Back, in the player and in Shorts.
- A list that fails to load says "Could not load. Press A to retry." and A loads it again (for example History, a channel or a playlist). Failed account actions still say "Could not save".
- Home: the focused chip is distinct from the active one, the next card peeks in at the edge of scrolling shelves, a Shorts row waits for the row of videos above it to fill, and the Shorts channel name sits above a two-line title.
- Player hints, title, Shorts hints and Shorts action labels stay legible over bright video (at least 4.5:1 measured).

### Fixed

- Music Home: the card size now fits two card shelves under the mood chips, so Recently played, favourites and Most played show without scrolling; the members line only takes room on a shelf that has a members item.
- Output 848/852 pixels wide no longer crashes; 640×480 keeps 5:4, and the HDMI-to-VGA crash right after the Vulkan logo is gone (#7).
- Channel tabs retry when YouTube refuses the first browse request with HTTP 400 (#47).
- Subscriptions no longer show a big empty band above the channels row (#27); the Library loads faster and its thumbnails arrive sooner (#28).
- Closing the app no longer races the library writer against a destroyed SDL condition (#42).
- SD output: Automatic stops at 480p, so 480 consoles no longer decode a 1080p source only to shrink it; the picture stopping while the sound went on came from the quality steps that followed (#79). Shorts keep 480×854.
- The display retries the swapchain once when the kernel moves the viewport between choosing the output and opening it.
- Video chroma planes use 4-byte aligned offsets in the staging buffer; an 854×468 source no longer fails on the safe path.
- Music: the queue moves on when the audio queue stalls after the end or when a track fails; album art and avatars are requested at card size.
- The Library opened before the account answered now fills in when it does.
- In Arabic with large text on SD, the Settings arrows no longer cover the value.

### Removed

- The PC server, its services and the Node bridge left the repository, and the player no longer has server paths (#48). v0.3.2 remains the last release with the companion server.

## [0.3.3] — 2026-11-26

### Added

- Shorts are grouped into one row of smaller 9:16 cards in search, Home (public and signed in), Subscriptions, History, Watch later and Library, placed where the first Short appeared. `shorts=row|hide` in Settings (Show Shorts); hiding keeps pagination indexes intact. The channel Shorts tab is unchanged.
- Automatic error reports (#41): the app keeps a durable session marker; after a crash or failed start the launcher sends a sanitized report (IPv4/IPv6, host:port, video IDs, Cast/Wi-Fi names, cookies, tokens and user paths removed) within a 1.5 s bound and shows a receipt code. Opt out with `no-error-reports.txt` or Settings → Error reports. Leaving through the Xbox button or Xbox Home is not a crash: a title-termination callback marks the session clean while the app is healthy, and a stalled app (no progress for 5 s, or 30 s on one startup step) or a fatal error stays reportable. The receiver (`tools/error-reports/`) classifies reports, keeps network/YouTube refusals as counters only, and opens private triage only for crash/startup signatures seen on three installations. [Privacy](docs/PRIVACY.md).
- Org CI: PR builds and tagged release drafts are built inside the pinned public `ghcr.io/revive360/devkit` image, with SHA256SUMS and signed build provenance for the ZIP, 7z and XEX.

### Changed

- Console-only Settings: the PC server row and the notebook/both sleep options were removed; legacy `server=` and `sleep_what=notebook|together|xbox_notebook` values load as console-only. READMEs and the package no longer include PC server instructions or `server.example.txt`; v0.3.2 is the last release with the PC server.
- The sleep timer marks the session clean before powering the console off.

### Fixed

- Search results no longer leave an empty row between rows: a card whose text crossed the footer was dropped entirely (#21).
- Opening a video with the Nest busy (another Cast/Bluetooth app holding it) or silent no longer hangs: after 9 s the video plays on the TV with the existing notice and X retries the Nest; 25 s of tolerance during playback is unchanged (#12).
- Members-only videos opened through the TV account stop at the first HTTP 403 (MP4, HLS, fixed quality) with a specific message instead of retrying with a generic error; ordinary videos still renew their links (#11).

## [0.3.2] — 2026-11-25

### Added

- Watch later and resume without an account, stored beside the app with bounded atomic snapshots, progress bars and confirmed local clearing. Account lists remain separate.
- Local clearing settings show actual counts with units, an explicit empty state and separately labeled storage limits in all four languages.
- Text without a font glyph is omitted in the per-font layout cache before fitting/shaping; Arabic joining/bidi controls and literal question marks are preserved. Emoji-only titles render empty.
- Channel Shorts cards and tab, protocol-relative artwork URLs and JPEG fallback for unsupported ytimg artwork. [Behavior and validation](docs/LOCAL-LIBRARY.md).

- Public search suggestions with debounced/cancellable anonymous lookup, session recent searches in the same list, and Series-style LB filters for type, duration, upload-date period and relevance/view-count order. Typed channel/playlist results open their pages; filtered continuations retain their query/params/language. English, Portuguese, Spanish and Arabic include 4:3/large-text layouts. Current YouTube durations use 3-minute boundaries. Removed legacy upload-date ordering after it was measured being ignored; view-count order worked in real WEB results (see `docs/SEARCH.md`).
- Native H.264 1080p30 decoding uses the measured Xenon VMX kernels, six FRAME workers across HW 0,2,4,1,3,5 and a larger bounded frame queue. Only known 1080p sources up to 30.1 fps omit deblocking; `h264_loop_filter=full` restores the complete filter after restarting the app. Smaller/unknown/high-cadence sources retain full filtering. The isolated decoder median is 22.57 ms/frame. On the owner’s Xbox on 2026-11-25, an action video sustained 30.00 fps without frame loss; football ran at 29.97 fps with one synchronization correction per minute, matching 720p. This does not promise 1080p60. Native 1080p output requires HDMI with 1080p progressive selected in the Xbox dashboard.
- Saved Nest IPs connect directly; metadata discovery runs in the background. Cast clock filtering and bounded picture correction keep Wi-Fi status jitter from changing playback cadence.
- Signed app updates through a separate `default.xex` launcher with startup confirmation and rollback. Migrate by copying the complete package once; keep account/settings files.
- Board simulation through `XT_BOARD` / `board-sim.txt`, bounded fault/delay/mapped-memory controls and durable output/font checkpoints for isolated qualification.
- Fixed 480p/360p/240p/144p H.264 choices in Settings and the player's Series-style Y Quality menu. During playback, choices follow the video's direct AVC/AAC offers; selection preserves position/pause and warns under sustained pressure without switching source or falling back to a PC. Existing Automatic/720p60/1080p30 profiles retain their adaptive ladder. New messages are available in Portuguese, English, Spanish and Arabic.

### Validated on Xbox — 2026-11-25

- Native 1080p output is sharp with HDMI and 1080p progressive selected in the Xbox dashboard. With the dashboard output at 720p, the app downscales and fast movement can show aliasing. Source quality and display output remain separate choices.
- Account Music, search filters and suggestions, Watch later and resume without an account, Y Quality, the SponsorBlock skip button and Settings were validated with the controller on the owner’s Xbox.

### Fixed

- Video search stays anonymous with a connected TV account, with or without filters and throughout pagination. Catalogue failures retain route, HTTP and numeric API/transport diagnostics without credentials or personal data; HTTP 200 error bodies are rejected.
- Start (☰) prompts on video cards say Save / options in all four languages, with room reserved in the 4:3/large-text footer. Music history uses a clock without a detached arrow; the heart tip is rounded.
- Cropped video quality uses its width class for display (1920×800/24 appears as 1080p24 in the player and Y menu). Source/decode limits, fixed-height matching and recovery still use real dimensions. Account Music shortcuts have local clock/list/heart artwork.
- Xbox MP4 opening and seeks above 2 GiB retain exact 64-bit sizes/offsets by avoiding an unsafe xsdk GCC combine optimization in FFmpeg's demuxer. Large-index and 60 fps/PQ fixtures reproduce the GCC defect in PowerPC emulation; the fix was validated on the owner’s Xbox on 2026-11-25. Opening logs now separate header/seek time and transferred bytes. [Cause and console procedure](bench/opening/README.md).

- Public Xbox packaging rejects benchmark/mute executables even with a stale OFF cache; independent package checks verify production trust in both launcher and app.

- Adaptive recovery uses the measured 1080p30 decoder cost as a floor and preserves higher costs observed in the session. Explicit worker priorities keep UI, PCM and network above video work; SponsorBlock retains its temporary HW5 TLS boost and restores the background priority afterward.
- Video drawing bypasses both UI scale axes, so SD and 1080 output use the whole physical framebuffer while menus retain their scale and margins.
- Cached same-video seeks, including SponsorBlock undo, notify the phone even when the fast reopen never appears as a sampled loading state. Continuous playback keeps its existing notification rate.
- Corona 480i/component simulation selects the kernel SD viewport in both native and safe paths, even when the reported signal is HD. A bounded `board-sim.txt` contract supports board/driver/mode/cable overrides for isolated testing, preserving real hardware detection, viewport and signal timings.
- SD/interlaced dashboard modes use the kernel's existing framebuffer dimensions consistently across display surfaces, swapchain and presentation. 480i/576i/480p preserve the dashboard scaler/signal and use its 4:3/widescreen aspect, including non-square PAL pixels. Boot logs include mode, connector and actual viewport.
- Quality recovery projects the next format from measured decode milliseconds per frame, exact pixels and frame rate. Failed source/cadence steps stay remembered across seeks in the playback session, with increasing retry delays; transient network recovery remains possible.
- Corona/Winchester keep the native video path by default, preserving the tested 360 E baseline; other/unknown board families use the conservative framebuffer/staging path. `video-driver.txt` can explicitly select `safe`, `native` or `auto`. Board/path details appear in both durable boot logs and the normal app/UDP log.
- VOD quality decisions ignore startup and post-switch settling, then require sustained measured overload before descending one rung. A viable 720p30 stream stays at 720p; when no separate 720p30 source exists, 720p60 first tries 30 fps presentation before a lower resolution. Stable measured headroom still restores quality.
- Safe-mode output changes keep the existing display/framebuffer. Font/output resource replacements check GPU idle, reset completed command references and publish a new atlas before retiring the old one; language and fit changes do not recreate the display.
- Native GPU/display setup records checkpoints before register access, including LUT/scaler/surface/line-counter steps. Initial display-show failures free buffers and return an error before interrupt registration.
- Native startup records durable CRT, storage, video/GPU, font, memory, network and TLS checkpoints beside each XEX. First-frame acquire failures are reported instead of accepting an invalid buffer. See `docs/STARTUP-DIAGNOSTICS.md` for interpreting a freeze.
- Startup no longer requires DbgPrint, and the measured kernel exception handler is opt-in. Unsupported XNet limits/socket options can use standard defaults; access-denied errors and TLS validation remain enforced. ABadAvatar compatibility is untested.
- Without `server.txt`, default Automatic mode and settings toggles keep the server disabled. Home shows the native failure and console clock for certificate dates; server recovery instructions and the configured endpoint appear only when the server is effectively enabled.
- Public browsing distinguishes certificate date errors (with the console clock), other TLS failures, DNS, network loss and YouTube refusal in English, Portuguese, Spanish and Arabic. TLS verification remains enabled.
- Startup failures show the reason and recovery steps with a built-in font, persist `startup.log`, and wait for B. The launcher checks four Inter fonts (Arabic fonts load on demand) before handoff and reports launch failures/timeouts.
- Direct VOD playback can recover higher source quality after sustained measured decoder/network headroom, with cooldown and backoff after unsuccessful upgrades. The original profile ceiling survives cached seeks.

### Changed

- Update rules and signed app candidates try `revive360/tube360` first and `PedroHenrique0713/tube360` as a reserve. Both exact repository paths remain allowed through HTTPS redirects, with Ed25519 verification and SHA-256 unchanged. Older public apps need a complete manual package upgrade; see [repository transfer compatibility](docs/REPOSITORY-TRANSFER.md).

- Hold LT/RT to rewind/fast-forward with an accelerating destination preview; release seeks once and preserves pause. Speaker synchronization remains in Settings.

- SponsorBlock with Off, Skip button (default), and automatic skipping; Y skips or returns after an automatic skip, with community warning and attribution in English, Portuguese, Spanish and Arabic.
- Discreet timeline marks, private four-character SHA-256 prefix requests, background loading and bounded per-video session cache. Sponsors, self-promotion and subscription reminders are enabled; intros/outros are preserved.

- Music now tries the TV music catalogue with the existing account grant after a web Music refusal, exposes recent plays/playlists/likes, labels public fallback, and keeps continuation tokens with their original client. Account Music was validated on the owner’s Xbox on 2026-11-25; Music/TV recommendation parity is not guaranteed.

- Arabic interface, native YouTube locale and controller search keyboard (RB switches to Latin).
- Arabic titles in every UI language: contextual forms, lam-alef, bidi and per-character Noto Sans Arabic fallback loaded on demand.
- Full app packages now include four Noto fonts/OFL and FriBidi LGPL notices; copy the complete folder once.

### Known limits

- Fat board families still have no physical acceptance test; simulation does not establish hardware compatibility.
- Arabic still needs native-speaker review.

## [0.3.1] — 2026-11-24

### Fixed

- Videos open again when Google flags your IP for unusual traffic: the watch page redirects to `google.com/sorry`, so the visitor session and the player script now come from routes outside that check.
- Estimated dislike counts load: the public Return YouTube Dislike endpoint refused the app's generic agent with HTTP 403.
- The phone's cast list shows the app's own name (Tube360, or the name in `marca.txt`) instead of a fixed "YouTube 360".

### Known

- Phone casting works with the TV code from the Phone panel; the console is not yet listed by itself in the phone's cast list.

## [0.3.0] — 2026-11-24

Prepared against the last public release baseline, `89a7158` (`git log 89a7158..HEAD`).

### Added

- Comments with controller scrolling/pagination and labeled Return YouTube Dislike estimates.
- Eight playback speeds from 0.25× to 2× with pitch preservation, TV sound at changed speed, and repeat-video with native timer priority.
- 4:3 / 480 CRT layout with safe margins, fit/fill picture modes, large text in SD/HD, and Spanish alongside English/Portuguese.
- Signed Ed25519 YouTube rule updates with compatibility rollback: when YouTube changes something, the console picks up the fix without a new version. In-app replacement of the app itself is held back to v0.3.1 (its launcher froze on a real console in testing).

- Console-only YouTube over HTTPS, with native H.264/AAC playback and no PC requests when `server.txt` is absent.
- TV-code account sign-in stored on the console, recommendations, subscriptions, library, Watch later,
  history/resume, ratings, channel actions and account playlists.
- Native channel and Music browsing: Explore/charts, mixes, search, albums/artists, radio, audio-only queues,
  Now playing, optional lyrics and transitions between audio and video.
- Native phone receiver with SSDP/DIAL discovery, YouTube lounge TV-code pairing, playback queues,
  seek, volume and mute; account, Music and timer priorities survive phone commands.
- Direct Google Cast v2 control from the console, selected audio sent to the speaker, speaker-clock video,
  ownership handoff with an optional server and a saved pending STOP journal.
- Sleep timer runs on the console: 15 min to 2 h or end of video, 60 s warning with volume fade, then the Xbox powers off. No PC needed.
- Members-only badges in home/search/channel grids, explicit access notices and account-backed playback for eligible channel members. Paid access is not bypassed.
- VOD captions, track/language selection, chapters and player metadata.
- Automatic / 720p60 / 1080p30 source profiles, 720p/1080p output selection and original/dubbed audio choices.
  Original audio is preferred over automatic dubbing, including on Nest and in server reserve streams.

### Changed

- H.264 is the primary playback path. The PC is an optional reserve, with original AVC/AAC remuxing when
  possible and MPEG-1/MP2 conversion retained for compatibility.
- Direct playback retries fresh connections, resumes byte ranges and negotiates lighter native sources before
  server reserve; pressure can reduce presentation to 30 fps without restarting the audio clock.
- H.264 decoding uses Xenon-safe VMX paths and mapped video surfaces when supported, with a safe copy fallback.
- Native 1080p framebuffer support, filtered downscaling and private build copies of display dependencies.
- Sidebar access across screens, channel banners, round avatars, library artwork, Music shelves and the
  player icon row below the timeline, with direct like/dislike controls and B navigation by focus level.
- Server live starts at the live edge, keeps video/audio aligned and recovers interrupted streams.
- Nest seeks can reuse an active resource; handoffs fence old sessions, wait for confirmed silence and retain
  TV audio in reserve. Brief speaker network interruptions no longer immediately bounce audio to the TV.
- Exit waits up to five seconds for speaker silence; pending stops can recover on the next launch.
- Isolated recorded account/catalog/media fixtures, local TLS Cast receivers and quality/network probes cover
  the combined native and reserve paths without production accounts or devices.
- Bilingual console-first installation and troubleshooting, versioned allowlist packaging and release/privacy notes.

### Known limits


- HD source profiles do not guarantee sustained 60 fps or 1080p on every console/video/network. Hardware
  acceptance includes actual source, presented rate, audio continuity and both output sizes.
- Direct live Nest audio and live captions still need a common verified clock; live currently uses TV audio.
- YouTube may reject unofficial clients or TV grants; Music can fall back to public browsing.
- Direct audio may continue on an unreachable speaker after a forced app exit. Leave playback with B first.

[0.3.0]: https://github.com/revive360/tube360/compare/89a7158...v0.3.0
