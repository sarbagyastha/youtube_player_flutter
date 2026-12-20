import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:flutter/gestures.dart';
import 'package:flutter/widgets.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:material_ui/material_ui.dart' show MaterialApp, Scaffold;
import 'package:plugin_platform_interface/plugin_platform_interface.dart';
import 'package:youtube_player_flutter/youtube_player_flutter.dart';
import 'package:youtube_player_platform_interface/youtube_player_platform_interface.dart';

/// Live streams of a YouTube channel.
///
/// YouTube embeds a channel's current live stream as
/// `https://www.youtube.com/embed/live_stream?channel=<CHANNEL_ID>`: the
/// placeholder `live_stream` takes the video id's place, and the `channel`
/// player var says whose stream to play. `live_stream` is 11 characters of
/// `[A-Za-z0-9_-]`, the exact shape of a video id, so anything that keeps
/// the "id" and drops `channel` loses the channel YouTube is meant to play.

const _videoId = 'jfKfPfyJRdk';
const _channelId = 'UCSJ4gkVC6NrvII8umztf0Ow';
const _channelLiveEmbed =
    'https://www.youtube.com/embed/live_stream?channel=$_channelId';

final class _RecordingHost implements YoutubePlayerHost {
  final calls = <(PlayerMethod, List<Object?>)>[];
  final _events = StreamController<PlayerEvent>.broadcast(sync: true);

  void emit(PlayerEvent event) => _events.add(event);

  @override
  Stream<PlayerEvent> get events => _events.stream;

  @override
  Stream<NavigationRequest> get navigations => const Stream.empty();

  @override
  bool get supportsElementControl => true;

  @override
  void setHiddenElements(Set<PlayerElement> elements) {}

  @override
  void resolveClick(int clickId, {required bool allow}) {}

  @override
  Stream<bool> get fullscreenChanges => const Stream.empty();

  @override
  void call(PlayerMethod method, [List<Object?> args = const []]) =>
      calls.add((method, args));

  @override
  Future<Object?> query(
    PlayerMethod method, [
    List<Object?> args = const [],
  ]) async {
    calls.add((method, args));
    return null;
  }

  @override
  void setBackgroundColor(Color color) {}

  @override
  void exitFullscreen() {}

  @override
  Widget buildView({
    Set<Factory<OneSequenceGestureRecognizer>> gestureRecognizers = const {},
  }) => const SizedBox.expand();

  @override
  void dispose() {}
}

final class _RecordingPlatform extends YoutubePlayerPlatform
    with MockPlatformInterfaceMixin {
  final hosts = <_RecordingHost>[];
  final params = <YoutubeHostParams>[];

  @override
  bool openExternal(Uri uri) => true;

  @override
  Future<YoutubePlayerHost> createHost(YoutubeHostParams params) async {
    this.params.add(params);
    final host = _RecordingHost();
    hosts.add(host);
    return host;
  }
}

/// Mounts [controller] in the public `YoutubePlayer` widget, which is what
/// creates the native host.
Future<void> _mount(
  WidgetTester tester,
  YoutubePlayerController controller,
) async {
  await tester.pumpWidget(
    MaterialApp(
      home: Scaffold(
        body: YoutubePlayer(controller: controller, autoFullScreen: false),
      ),
    ),
  );
  await tester.pump();
  await tester.pump();
}

void main() {
  late _RecordingPlatform platform;

  setUp(() => YoutubePlayerPlatform.instance = platform = _RecordingPlatform());

  group('live stream URLs of a single video', () {
    test('resolve to the stream video id', () {
      for (final url in [
        'https://www.youtube.com/live/$_videoId',
        'https://www.youtube.com/live/$_videoId?si=abc&feature=share',
        'https://m.youtube.com/live/$_videoId',
        'https://www.youtube.com/watch?v=$_videoId',
        'https://youtu.be/$_videoId',
        'https://www.youtube.com/embed/$_videoId',
        'https://www.youtube-nocookie.com/embed/$_videoId',
      ]) {
        expect(
          YoutubePlayerController.convertUrlToId(url),
          _videoId,
          reason: url,
        );
      }
    });

    testWidgets('loadVideo loads the stream video id', (tester) async {
      final controller = YoutubePlayerController();
      addTearDown(controller.close);
      await _mount(tester, controller);
      final host = platform.hosts.single..emit(const ReadyEvent());
      await tester.pump();
      host.calls.clear();

      controller.loadVideo('https://www.youtube.com/live/$_videoId');
      expect(host.calls.single.$1, PlayerMethod.loadVideoById);
      expect(host.calls.single.$2, [
        {'videoId': _videoId},
      ]);
    });
  });

  group('channel live stream URLs', () {
    // These carry a channel, not a video: there is no video id to extract,
    // so they must not resolve to some other id.
    test('channel page live URLs are not video ids', () {
      for (final url in [
        'https://www.youtube.com/channel/$_channelId/live',
        'https://www.youtube.com/@LofiGirl/live',
        'https://www.youtube.com/c/LofiGirl/live',
        'https://www.youtube.com/user/LofiGirl/live',
      ]) {
        expect(
          YoutubePlayerController.convertUrlToId(url),
          isNull,
          reason: url,
        );
      }
    });

    test('the embed/live_stream placeholder is not a video id', () {
      expect('live_stream', hasLength(11), reason: 'same shape as a video id');
      expect(
        YoutubePlayerController.convertUrlToId(_channelLiveEmbed),
        isNot('live_stream'),
        reason:
            'the channel query is dropped, so YouTube cannot tell '
            'which channel to play',
      );
    });

    test('a bare live_stream placeholder is not a video id', () {
      expect(YoutubePlayerController.convertUrlToId('live_stream'), isNull);
    });

    test('a related live_stream link does not play in place', () {
      final uri = Uri.parse('$_channelLiveEmbed&feature=emb_rel_end');
      expect(YoutubePlayerController.relatedVideoId(uri), isNull);
    });

    testWidgets('loadVideo never loads live_stream without its channel', (
      tester,
    ) async {
      final controller = YoutubePlayerController();
      addTearDown(controller.close);
      await _mount(tester, controller);
      final host = platform.hosts.single..emit(const ReadyEvent());
      await tester.pump();

      try {
        controller.loadVideo(_channelLiveEmbed);
      } on AssertionError {
        // Rejecting the URL is fine; loading the wrong stream is not.
      }
      final loaded = [
        for (final (method, args) in host.calls)
          if (method == PlayerMethod.loadVideoById) args.single,
      ];
      expect(
        loaded,
        isNot(contains(equals({'videoId': 'live_stream'}))),
        reason: 'loadVideoById cannot carry a channel',
      );
    });

    test('fromVideoId(live_stream) is rejected', () {
      expect(
        () => YoutubePlayerController.fromVideoId(videoId: 'live_stream'),
        throwsAssertionError,
      );
    });

    testWidgets('fromChannelLive plays the requested channel', (tester) async {
      final controller = YoutubePlayerController.fromChannelLive(
        channelId: _channelId,
      );
      addTearDown(controller.close);
      await _mount(tester, controller);
      final params = platform.params.single;

      expect(params.videoId, 'live_stream');
      expect(params.playerVars['channel'], _channelId);
    });

    testWidgets('each channel gets its own channel id', (tester) async {
      const otherChannel = 'UC4R8DWoMoI7CAwX8_LjQHig';
      for (final channelId in [_channelId, otherChannel, _channelId]) {
        final controller = YoutubePlayerController.fromChannelLive(
          channelId: channelId,
        );
        await _mount(tester, controller);
        expect(platform.params.last.playerVars['channel'], channelId);
        await tester.pumpWidget(const SizedBox());
        controller.close();
      }
      expect(platform.params, hasLength(3));
    });

    test('a channel live URL resolves to its channel id', () {
      for (final url in [
        _channelLiveEmbed,
        'https://www.youtube.com/channel/$_channelId/live',
      ]) {
        expect(
          YoutubePlayerController.convertUrlToChannelId(url),
          _channelId,
          reason: url,
        );
      }
    });
  });

  group('embed page', () {
    test('passes a channel player var through to YT.Player', () {
      final page = buildPlayerPage(
        const YoutubeHostParams(
          videoId: 'live_stream',
          playerVars: {'channel': _channelId},
        ),
        origin: 'https://example.com',
      );
      expect(page, contains('"videoId":"live_stream"'));
      expect(page, contains('"channel":"$_channelId"'));
    });
  });
}
