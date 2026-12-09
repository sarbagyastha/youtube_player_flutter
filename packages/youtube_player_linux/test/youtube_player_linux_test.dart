import 'package:flutter_test/flutter_test.dart';
import 'package:youtube_player_linux/youtube_player_linux.dart';
import 'package:youtube_player_platform_interface/youtube_player_platform_interface.dart';

void main() {
  test(
    'requires a host-name-like app id before starting native resources',
    () async {
      for (final appId in [
        null,
        '',
        'not a host',
        'example/app',
        '-example.com',
        'example..com',
      ]) {
        await expectLater(
          LinuxYoutubePlayer().createHost(
            YoutubeHostParams(playerVars: const {}, appId: appId),
          ),
          throwsArgumentError,
          reason: 'appId: $appId',
        );
      }
    },
  );
}
