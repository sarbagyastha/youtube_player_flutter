## 0.1.4

**December 22, 2026**

- `preferOriginalAudio` in `YoutubeHostParams` and `buildFrameScript`, to switch a dubbed video back to its original audio.

## 0.1.3

**November 21, 2026**

- Keep the video filling its frame (letterboxed) after a resize; YouTube's own sizing could go stale and leave it off-center or cropped.

## 0.1.2

**November 17, 2026**

- Improve pub score.

## 0.1.1

**November 16, 2026**

- Add a minimal example.

## 0.1.0

**November 16, 2026**

- `PlayerElement`, `buildFrameScript` and `YoutubePlayerHost.setHiddenElements` / `resolveClick` / `supportsElementControl` for hiding YouTube's player UI elements and intercepting clicks on them.
- `YoutubePlayerHost.navigations` emits `NavigationRequest`s that say which element was clicked.
- Initial preview: `YoutubePlayerPlatform`, `YoutubePlayerHost`, the IFrame API protocol and the shared player page.
- The player page preconnects to YouTube, ticks on a timer, drops unchanged ticks, and derives the client identity from its own origin when none is given.
