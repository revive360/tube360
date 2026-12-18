# Screenshot notes

## 0.4.5 captures

The 0.4.5 images come from the desktop app of this release (`lanc-045`, version string 0.4.5), with the production UI, captured at 1920×1080 and saved for the README at 1280×720 (JPEG, no metadata). The app is the normal PC build relinked with the same development-only capture transport as 0.4.1 and 0.4.3 (kept outside the repository): it only reaches the network for public YouTube data, without any sign-in, and refuses any request that carries an Authorization header. Offscreen SDL, dummy audio. No account is connected in these images (guest mode); the Home, search, channel, video, Music and Podcasts content is public YouTube data as it was on 2026-12-17. SponsorBlock data is the public community database.

| File in `docs/img/` | Content |
|---|---|
| `miniplayer.jpg` | Home with a video playing in the miniplayer (Veritasium, public) |
| `stats.jpg` | Stats for nerds over the player |
| `music-speed.jpg` | Music Now playing with the speed panel open |
| `podcasts.jpg` | Music, Podcasts tab scrolled to the Outer space and Cold cases rows (public shows) |
| `home-loading.jpg` | Home while loading: placeholder cards |
| `search-instant.jpg` | Search showing results while typing |
| `search-avatar.jpg` | Search with a channel result: round avatar, verified badge, views and dates |
| `channel-cards.jpg` | Channel page: subscribers and videos in the header, views and age on every card |

The site uses the miniplayer and speed-panel captures in `site/src/assets/v045/{en,pt-BR}/` (WebP). They illustrate layout on the PC renderer; they do not measure Xbox frame rate.

## 0.4.3 captures

Six README images come from the 0.4.3 desktop app (tree `lanc-043`), with the production UI at 1280×720 (640×480 for the 4:3 settings one), saved as JPEG without metadata. The app is the normal PC build relinked with a development-only capture transport (the same `capture-transport.cpp` the 0.4.1 captures used, kept outside the repository): it answers from a local cache of public YouTube responses and only goes to the network, without any sign-in, for what the cache lacks. It refuses any request that carries an Authorization header, so no real account can be reached. Offscreen SDL, dummy audio.

The account is the fictional "Demo" one, driven through recorded fixtures: its Home lists real public videos (the same set as the 0.4.1 Home) and the watched bars come from a seeded local history of those public ids. The comment texts are fictional ("Demo viewer N"; no creator, pinned or heart badge) and appear beside a real public video fetched live (Veritasium, WbM7GP7QoEM, one frame). The names, the Pinned, Creator and Author badges, the creator heart, likes, reply counts and dates all come from the fixture: Veritasium did not write, pin or heart any of these comments. The lyrics are the public-domain hymn "Amazing Grace" on the track by Sissel (YouTube Music video `RvEt0cBxhGE`), with the timed text YouTube Music itself serves (source line "Musixmatch" visible on screen); no lyrics were written for the capture. The cover, thumbnails and titles are the real public ones.

| File in `docs/img/` | Content |
|---|---|
| `comments-replies.jpg` | Comments panel beside the video, replies to a comment open (fictional comments, no badges) |
| `lyrics.jpg` | Music Now playing, Lyrics tab, the line being sung highlighted |
| `home-watched.jpg` | Home on For you, with the watched-progress bar on the cards |
| `screen-shape.jpg` | Settings, Video, Screen shape: 4:3, at 640×480, with the help line of 0.4.3 |
| `screen-shape-hd.jpg` | The same row in HD (1280×720), greyed out because the option only applies to 480 outputs |
| `icons-360.jpg` | Music Now playing with Button icons set to Xbox 360 |
| `keyboard-qwerty.jpg` | Search with the QWERTY keyboard, real public suggestions |

The site uses the same captures in `site/src/assets/v043/{en,pt-BR}/` (WebP, the pt-BR ones with the app in Portuguese; the 4:3 one there is the same Settings capture at 640×480). Card stats on the Home (views, "months ago") stay in English in the Portuguese capture because the fixture carries them as text, as in 0.4.1. They illustrate layout on the PC renderer; they do not measure Xbox frame rate.

## 0.4.1 captures

The README table uses the 0.4.1 images below. They were captured from the 0.4.1 desktop app (commit 229f6af plus the Music Home fix 709e05c) with the production UI, at 1920×1080 and downscaled to 1280×720, saved as JPEG without metadata.

The account is a fictional "Demo" one, driven through recorded fixtures: no real account, token or phone of anyone was used. The channels, videos and pages shown (Veritasium, Kurzgesagt, NASA, Linus Tech Tips, HALO and the YouTube Music public pages) are public YouTube data, fetched once on 2026-11-30 and reused from a local cache. The images illustrate layout on the PC renderer; they do not measure Xbox frame rate.

| File in `docs/img/` | Content |
|---|---|
| `home.jpg` | Home |
| `watch-next.jpg` | Watch screen: Up next, From the channel and Related |
| `player.jpg` | Player |
| `shorts.jpg` | Shorts player |
| `channel.jpg` | Channel page (NASA) |
| `search-results.jpg` | Search results with a channel result |
| `music-home.jpg` | Music Home |
| `music-explore.jpg` | Music Explore |
| `music-now.jpg` | Music Now playing |
| `music-search.jpg` | Music search with the top result |
| `library.jpg` | Library with Your videos |
| `text-size.jpg` | Text size: Larger |
| `settings.jpg` | Settings in sections |
| `exit.jpg` | "Exit Tube360?" confirmation |
| `phone-remote.jpg` | Phone remote: a real phone browser screenshot of the remote page placed beside the TV capture |
| `hero.jpg` | The Home capture cropped to 1600×820 |

## v0.3.0 captures (no longer in the README table)

App images are JPEGs (1280×720, or 640×480 for the CRT captures), captured from the current desktop app with the production UI/player,
a dedicated HOME/assets directory and recorded transports. They illustrate console mode;
they do not measure Xbox frame rate or prove access to a real account, phone or speaker.

| File in `docs/img/` | Content |
|---|---|
| `home.jpg` | Public Palmeiras highlights and TV Palmeiras behind-the-scenes videos; guest home |
| `search.jpg` | Controller keyboard with “Palmeiras goleadas” |
| `search-results.jpg` | Curated public results for the same query |
| `channel.jpg` | TV Palmeiras, public avatar and videos, no signed-in account |
| `player.jpg` | A real excerpt of Palmeiras 8×1 Independiente Petrolero, native H.264/AAC player |
| `rate.jpg` | Current player with the Like icon focused; fictional Demo account |
| `up-next.jpg` | Native countdown to TV Palmeiras’s Palmeiras 5×0 São Paulo behind-the-scenes video |
| `settings.jpg` | Settings with fictional Demo account; no personal identity |
| `signin.jpg` | Account TV-code panel; `DEMO-CODE` is a nonfunctional placeholder |
| `sleep-timer.jpg` | Native console shutdown warning with football behind it |
| `cast.jpg` | Native phone panel, loopback receiver, placeholder `123 456 789 012` |
| `nest.jpg` | Native sound menu with generic Google Nest configuration; no real speaker connection |
| `members-badge.jpg` | Synthetic member badge in the TV Palmeiras layout; the card explicitly says Demo |
| `members-only.jpg` | Native channel-members refusal driven by a synthetic player response |
| `hero.jpg` | 1600×820 HTML composition using the new home capture |

The public feed mixes 8×1, 6×2, 6×1, 5×0, 5×1, 4×0, 4×1, 0×5 and 0×3. It is a curated demonstration,
not an unmodified anonymous recommendation feed. Public metadata/thumbnails were fetched once and reused
locally with pauses between requests. The player uses a 20-second excerpt of
[SBT Sports’s Palmeiras 8×1 highlights](https://www.youtube.com/watch?v=68WY6G_wjoY).
TV Palmeiras material includes [5×0 São Paulo](https://www.youtube.com/watch?v=jzeFpEF6FQ8),
[6×2 CSA](https://www.youtube.com/watch?v=5sVEcIZQlL0),
[6×1 Remo](https://www.youtube.com/watch?v=6ElN1CStOUE) and
[0×5 Independiente Petrolero](https://www.youtube.com/watch?v=JQ_uHzugp8c).

No active live stream was found on the channel’s public Streams tab during capture. Public searches did
not provide a verifiable TV Palmeiras members-only item, so membership behavior is shown with synthetic
responses rather than claiming that a public video is exclusive. No real account or member video was opened.
The Nest address is documentation-only, and the screenshot stops before applying the speaker selection.

The old rating modal is no longer reachable in this version: Like and Dislike are direct player actions.
The new `rate.jpg` therefore captures the actual current icon row. All images were opened and reviewed;
titles deliberately use the app’s normal ellipsis, and the home’s next row remains partly visible as its
normal scrolling affordance. JPEG/PNG metadata is stripped before distribution. The website copies match
`docs/img/`; `player-clean.jpg` is a still from the same public excerpt. Its interactive preview is simplified.

## Final integration captures

The final merged app adds `comments.jpg`, `speed.jpg`, `spanish.jpg`, `crt.jpg`, `crt-fill.jpg`, `large-text.jpg` and `dislikes.jpg`, with byte-identical website copies. All were opened and inspected. Comments use clearly fictional “Torcedor · Demo” names and synthetic text/counts; the RYD count is a demonstration value, not a measured count for the public clip. Footage is the same public Palmeiras excerpt used by the release captures. No account login, external speaker or console was used.

Comments, speed, Spanish settings, large text and dislike count: 1280×720. CRT fit/fill: actual 640×480 framebuffer, with letterboxing or crop respectively. JPEG metadata was stripped and the final metadata/byte audit covers the copies in the built website too. These images prove layout on the PC renderer; they do not certify physical CRT overscan, Xbox performance or listening quality.
