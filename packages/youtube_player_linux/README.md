<p align="center">
<img src="https://raw.githubusercontent.com/sarbagyastha/youtube_player_flutter/main/packages/youtube_player/misc/logo_512.png" width="120" alt="youtube_player_linux" />
</p>

# youtube_player_linux

The Linux implementation of [`youtube_player`](https://pub.dev/packages/youtube_player). It hosts the YouTube IFrame Player API in WebKitGTK and composites the result as a Flutter texture through `wayland_native_view`.

Flutter Linux does not have platform views, so the package runs WebKitGTK in a small helper process connected to a nested Wayland compositor. This keeps normal Flutter compositing: controls can draw above the player, clips and transforms apply, and fullscreen moves the same texture into a route. The host application can use either X11 or Wayland; only the embedded WebKitGTK helper needs Wayland client support.

## Usage

This package is [endorsed](https://flutter.dev/to/endorsed-federated-plugin): depend on `youtube_player` and this implementation is included automatically.

Linux has no bundle identifier, so `YoutubePlayerParams.appId` is required. Use a lowercase host-name-like identifier, for example `com.example.myapp`.

## System requirements

- WebKitGTK 4.1, version 2.40 or newer
- Wayland client libraries
- The Linux build dependencies of `wayland_native_view`: wayland-server, xkbcommon, pixman, EGL, and epoxy

On Debian or Ubuntu, the development packages are typically:

```sh
sudo apt install libwebkit2gtk-4.1-dev libwayland-dev libxkbcommon-dev libpixman-1-dev libegl-dev libepoxy-dev
```

On Fedora:

```sh
sudo dnf install webkit2gtk4.1-devel wayland-devel libxkbcommon-devel pixman-devel mesa-libEGL-devel libepoxy-devel
```

`xdg-open` is used for opening external links.

## Input note

Flutter Linux does not expose platform-view gesture recognizers. The texture view receives pointer input whenever it is hit, and `YoutubePlayerParams.pointerEvents` can disable player input. Flutter widgets drawn above the player still receive input normally.
