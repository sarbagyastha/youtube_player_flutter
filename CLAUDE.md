# youtube_player (melos/pub workspace)

## Commands
- Install deps: `flutter pub get` (workspace root; no separate bootstrap)
- Publish-readiness check: `dart run melos run pana`
- Analyze: `flutter analyze` inside a package dir
- Release: `/release <package> [patch|minor|major]`

## Layout
- Publishable: `packages/youtube_player_iframe_web` → `youtube_player_iframe` (arrow = depended on by). `youtube_player_flutter` now sits on top of the new family (`youtube_player` → `youtube_player_flutter`).
- New federated family (built from scratch, native WebViews driven by Pigeon Native Interop, with JNI on Android and FFI on Darwin; no webview_flutter): `youtube_player_platform_interface` → `youtube_player_android` / `youtube_player_darwin` (iOS+macOS, shared Swift) / `youtube_player_html` (web, js_interop, Wasm) → `youtube_player` (app-facing, endorses the impls). Regenerate Pigeon with `dart run pigeon --input pigeons/messages.dart` inside an impl package (macOS only). Android needs `ANDROID_HOME` set and the Kotlin compiled first (`cd packages/youtube_player/example/android && ./gradlew :youtube_player_android:compileReleaseKotlin`), because JNIgen reads class files.
- Roadmap: `youtube_player` is a plain IFrame player (no Flutter-drawn UI; custom UI only via `YoutubePlayer.controlsBuilder`). It will replace `youtube_player_iframe` (to be deprecated). `youtube_player_flutter` (11.0.0+) is built on it: Flutter-drawn controls through `controlsBuilder`, and its own Flutter fullscreen (an opaque route the player is moved into with a GlobalKey), not yp's native fullscreen.
- `*/example` dirs are workspace members, never published.

## Conventions
- Each package has its own `CHANGELOG.md`: `## <version>`, then `**Month D, YYYY**`, then `- ` bullets (newest first).
- Release tags are `<prefix>-v<version>` (e.g. `yp_iframe-v6.0.4`). Prefixes: `yp_flutter` = youtube_player_flutter, `yp_iframe` = youtube_player_iframe, `yp_iframe_web` = youtube_player_iframe_web. New family: `yp` = youtube_player, `yp_pi` = youtube_player_platform_interface, `yp_android`, `yp_darwin`, `yp_html`, `yp_windows`, `yp_linux`. Older tags used full package names.
- Publishing happens only in CI (`.github/workflows/publish.yml`) when a tag is pushed. Never run `pub publish` locally.

## Gotchas
- New-family code uses primary constructors and the latest Dart syntax everywhere (SDK ^3.14.2, Flutter >=3.50.2).
- Pigeon is pinned to an exact version in the impl packages (Native Interop is Preview); upgrading means regenerating both and rebuilding the example on all three platforms. `youtube_player_darwin` is SwiftPM-only (no podspec; Flutter is dropping CocoaPods). Darwin compiles in Swift 5 mode with complete concurrency checking because the generated FFI bridge fails Swift 6 mode.
- New-family release order: platform_interface → android/darwin/html/linux → youtube_player → youtube_player_flutter.
- When a package's version bumps, update dependents' constraints (`youtube_player_iframe_web: ^x` in iframe) and release them after it. New family: `youtube_player_platform_interface: ^x` in android/darwin/html/linux/youtube_player, `youtube_player_android|darwin|html|linux: ^x` in youtube_player, and `youtube_player: ^x` in youtube_player_flutter. The release skill has the full table.
