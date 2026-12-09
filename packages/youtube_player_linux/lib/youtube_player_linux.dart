// Copyright 2026 Sarbagya Dhaubanjar. All rights reserved.
// Use of this source code is governed by a BSD-3-Clause license that can be
// found in the LICENSE file.

/// The Linux implementation of `youtube_player`.
///
/// **You don't depend on this package directly.** Add `youtube_player` to your
/// app; it includes this package and uses it automatically on Linux.
///
/// Each player runs in a WebKitGTK helper process connected to a nested
/// Wayland compositor, composited as a Flutter texture. Flutter overlays,
/// clipping, transforms and fullscreen routing keep working because the player
/// is not an overlay window.
///
/// Linux has no bundle identifier, so `YoutubePlayerParams.appId` is required.
///
/// ## Requirements
///
/// * Dart 3.14.2 or newer
/// * Flutter 3.50.2 or newer
/// * WebKitGTK 4.1, version 2.40 or newer
///
/// See the `youtube_player` package for the player API.
library;

import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:flutter/foundation.dart';
import 'package:flutter/gestures.dart';
import 'package:flutter/scheduler.dart';
import 'package:flutter/services.dart';
import 'package:flutter/widgets.dart';
import 'package:wayland_native_view/wayland_native_view.dart';
import 'package:youtube_player_platform_interface/youtube_player_platform_interface.dart';

/// Hosts players in WebKitGTK through a nested Wayland compositor.
final class LinuxYoutubePlayer() extends YoutubePlayerPlatform {
  /// Creates the Linux implementation.
  this;

  /// Registers this implementation. Called by the plugin registrant.
  static void registerWith() {
    YoutubePlayerPlatform.instance = LinuxYoutubePlayer();
  }

  @override
  Future<YoutubePlayerHost> createHost(YoutubeHostParams params) {
    final host = _LinuxHost(params);
    return host._start().then((_) => host);
  }

  @override
  bool openExternal(Uri uri) {
    unawaited(
      Process.start('xdg-open', [
        uri.toString(),
      ], mode: ProcessStartMode.detached).then<void>((_) {}).catchError((_) {}),
    );
    return true;
  }
}

final class _LinuxWindowFullscreen {
  static const _channel = MethodChannel('youtube_player_linux');

  static Future<void> set(String token, bool fullscreen) =>
      _channel.invokeMethod<void>('setWindowFullscreen', {
        'token': token,
        'fullscreen': fullscreen,
      });
}

final class _LinuxHost(final YoutubeHostParams _params) extends BridgeHost {
  static const _readyTimeout = Duration(seconds: 10);
  static final _appIdPattern = RegExp(
    r'^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?'
    r'(?:\.[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?)*$',
  );

  @override
  bool get supportsElementControl => true;
  late final WaylandNativeViewController _compositor;
  Process? _process;
  StreamSubscription<String>? _outputSubscription;
  final _ready = Completer<void>();
  bool _disposed = false;
  bool _failureReported = false;

  Future<void> _start() async {
    final appId = _params.appId?.trim().toLowerCase();
    if (appId == null ||
        appId.isEmpty ||
        appId.length > 253 ||
        !_appIdPattern.hasMatch(appId)) {
      throw ArgumentError.value(
        _params.appId,
        'YoutubeHostParams.appId',
        'Linux requires a valid host name.',
      );
    }
    final helper = _helperPath();
    _compositor = await WaylandNativeViewController.create(
      background: const Color(0x00000000),
      inputPassthrough: _params.pointerEvents != 'none',
      windowMode: WaylandWindowMode.maximized,
    );
    try {
      _process = await _compositor.launch(
        helper,
        const [],
        mode: ProcessStartMode.normal,
      );
    } on Object {
      unawaited(_compositor.dispose());
      rethrow;
    }
    final process = _process!;
    unawaited(process.stderr.drain<void>());
    _outputSubscription = process.stdout
        .transform(utf8.decoder)
        .transform(const LineSplitter())
        .listen(_onOutputLine, onError: (_) {}, onDone: _onProcessOutputDone);
    unawaited(process.exitCode.then(_onProcessExit));
    final origin = 'https://$appId';
    _write({
      'type': 'create',
      'baseUrl': '$origin/',
      'html': buildPlayerPage(_params, origin: origin),
      'frameScript': buildFrameScript(
        hidden: _params.hiddenElements,
        customElements: _params.customElements,
        interceptButtons: _params.interceptButtons,
      ),
      'debug': _params.debuggable,
      'userAgent': _params.userAgent,
      'backgroundColor': _params.backgroundColor?.toARGB32() ?? 0,
    });
    try {
      await _ready.future.timeout(_readyTimeout);
    } on TimeoutException {
      await disposeAsync();
      throw StateError('Timed out while starting the Linux YouTube player.');
    } on Object {
      await disposeAsync();
      rethrow;
    }
  }

  static String _helperPath() {
    final executable = File(Platform.resolvedExecutable).absolute.path;
    final bundle = File(executable).parent.path;
    return '$bundle/lib/youtube_player_linux_helper';
  }

  void _onOutputLine(String line) {
    Object decoded;
    try {
      decoded = jsonDecode(line);
    } on FormatException {
      return;
    }
    if (decoded is! Map) return;
    switch (decoded['type']) {
      case 'ready':
        if (!_ready.isCompleted) _ready.complete();
      case 'fatal':
        _reportFailure(
          StateError(
            decoded['message'] as String? ??
                'The Linux YouTube player stopped unexpectedly.',
          ),
        );
      case 'message':
        final json = decoded['json'];
        if (json is String) receiveFromPage(json);
      case 'navigation':
        emitNavigation(decoded['url'] as String? ?? '');
      case 'loadError':
        emitLoadError(
          YoutubeLoadError(
            description:
                decoded['message'] as String? ?? 'WebView load failed.',
            url: decoded['url'] as String?,
          ),
        );
      case 'fullscreen':
        emitFullscreen(decoded['fullscreen'] == true);
    }
  }

  void _onProcessOutputDone() {
    if (!_disposed) _finishUnexpectedly();
  }

  void _onProcessExit(int exitCode) {
    if (!_disposed) _finishUnexpectedly(exitCode: exitCode);
  }

  void _finishUnexpectedly({int? exitCode}) {
    _reportFailure(
      StateError(
        exitCode == null
            ? 'The Linux YouTube player process closed its output.'
            : 'The Linux YouTube player process exited with code $exitCode.',
      ),
    );
  }

  void _reportFailure(StateError error) {
    if (_failureReported) return;
    _failureReported = true;
    if (!_ready.isCompleted) {
      _ready.completeError(error);
    } else {
      emitLoadError(YoutubeLoadError(description: error.toString()));
    }
  }

  void _write(Map<String, Object?> message) {
    if (_disposed) return;
    try {
      _process?.stdin.writeln(jsonEncode(message));
    } on Object {
      // The process reports its exit through stderr or its exit future.
    }
  }

  @override
  void sendToPage(String json) {
    _write({'type': 'evaluate', 'json': json});
  }

  @override
  void setBackgroundColor(Color color) {
    _write({'type': 'backgroundColor', 'color': color.toARGB32()});
  }

  @override
  void exitFullscreen() {
    _write({'type': 'exitFullscreen'});
  }

  @override
  Widget buildView({
    Set<Factory<OneSequenceGestureRecognizer>> gestureRecognizers = const {},
  }) {
    return _LinuxPlayerView(host: this, gestureRecognizers: gestureRecognizers);
  }

  @override
  void disposeNative() {
    unawaited(disposeAsync());
  }

  Future<void> disposeAsync() async {
    if (_disposed) return;
    _disposed = true;
    if (!_ready.isCompleted) {
      _ready.completeError(StateError('The player was disposed.'));
    }
    final output = _outputSubscription;
    _outputSubscription = null;
    await output?.cancel();
    final process = _process;
    _process = null;
    if (process != null) {
      unawaited(process.stdin.close().catchError((_) {}));
      process.kill();
    }
    await _compositor.dispose();
  }
}

final class _LinuxPlayerView extends StatefulWidget {
  const _LinuxPlayerView({required this.host, this.gestureRecognizers});

  static var _nextWindowFullscreenToken = 0;

  final _LinuxHost host;
  final Set<Factory<OneSequenceGestureRecognizer>>? gestureRecognizers;

  @override
  State<_LinuxPlayerView> createState() => _LinuxPlayerViewState();
}

final class _LinuxPlayerViewState extends State<_LinuxPlayerView> {
  final _viewKey = GlobalKey();
  late final _windowFullscreenToken =
      'youtube_player.${++_LinuxPlayerView._nextWindowFullscreenToken}';
  StreamSubscription<bool>? _fullscreenSubscription;
  _LinuxFullscreenRoute? _route;
  bool _fullscreen = false;
  bool _nativeFullscreen = false;
  bool _windowFullscreen = false;

  @override
  void initState() {
    super.initState();
    _fullscreenSubscription = widget.host.fullscreenChanges.listen(
      _onFullscreenChanged,
    );
  }

  void _onFullscreenChanged(bool fullscreen) {
    _nativeFullscreen = fullscreen;
    if (!mounted) return;
    if (fullscreen) {
      _enterFullscreen();
    } else {
      _exitFullscreenRoute();
    }
  }

  void _setWindowFullscreen(bool fullscreen) {
    if (_windowFullscreen == fullscreen) return;
    _windowFullscreen = fullscreen;
    _LinuxWindowFullscreen.set(_windowFullscreenToken, fullscreen).ignore();
  }

  void _enterFullscreen() {
    if (_route != null) return;
    _setWindowFullscreen(true);
    setState(() => _fullscreen = true);
    final route = _route = _LinuxFullscreenRoute(builder: _buildFullscreen);
    route.popped.whenComplete(() {
      if (!identical(_route, route)) return;
      _route = null;
      if (mounted) setState(() => _fullscreen = false);
      _setWindowFullscreen(false);
      if (_nativeFullscreen) widget.host.exitFullscreen();
    });
    Navigator.of(context, rootNavigator: true).push(route);
  }

  void _exitFullscreenRoute() {
    final route = _route;
    _route = null;
    _setWindowFullscreen(false);
    if (mounted) setState(() => _fullscreen = false);
    if (route != null && route.isActive) route.navigator?.removeRoute(route);
  }

  Widget _buildNativeView() {
    return WaylandNativeView(
      key: _viewKey,
      controller: widget.host._compositor,
      inputPassthrough: widget.host._params.pointerEvents != 'none',
    );
  }

  Widget _buildFullscreen(BuildContext context) {
    return ColoredBox(
      color: const Color(0xff000000),
      child: _fullscreen
          ? SizedBox.expand(child: _buildNativeView())
          : const SizedBox.expand(),
    );
  }

  @override
  Widget build(BuildContext context) {
    if (_fullscreen) return const SizedBox.expand();
    return _buildNativeView();
  }

  @override
  void dispose() {
    unawaited(_fullscreenSubscription?.cancel() ?? Future<void>.value());
    _setWindowFullscreen(false);
    final route = _route;
    _route = null;
    if (route != null && route.isActive) {
      SchedulerBinding.instance.addPostFrameCallback((_) {
        if (route.isActive) route.navigator?.removeRoute(route);
      });
    }
    super.dispose();
  }
}

final class _LinuxFullscreenRoute extends PageRoute<void> {
  _LinuxFullscreenRoute({required this.builder});

  final WidgetBuilder builder;

  @override
  bool get opaque => true;

  @override
  bool get maintainState => true;

  @override
  Color? get barrierColor => null;

  @override
  String? get barrierLabel => null;

  @override
  Duration get transitionDuration => Duration.zero;

  @override
  Duration get reverseTransitionDuration => Duration.zero;

  @override
  Widget buildPage(
    BuildContext context,
    Animation<double> animation,
    Animation<double> secondaryAnimation,
  ) {
    return builder(context);
  }
}
