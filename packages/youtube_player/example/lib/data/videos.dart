/// Linux needs an explicit client identity because desktop apps have no
/// bundle identifier.
const exampleAppId = 'np.com.sarbagyastha.youtube-player.example';

/// Regular videos used across the demos.
const videoIds = [
  'tcodrIK2P_I',
  'H5v3kku4y6Q',
  'nPt8bK2gbaU',
  'K18cpp_-gP8',
  'iLnmTe5Q2Qw',
  '_WoCV4c6XOE',
  'KmzdUe0RSJo',
  '6jZDSSZZxjQ',
  'p2lYr3vM_1w',
  '7QUtEmBT_-w',
  '34_PXCzGw1M',
];

/// A 24/7 live stream (Lofi Girl synthwave radio).
const liveVideoId = '4xDzrJKXOOY';

/// A 360° video (Google Spotlight Stories: HELP).
const sphericalVideoId = 'G-XZhKqQAHU';

/// A public playlist (Flutter Widget of the Week).
const playlistId = 'PLjxrf2q8roU23XGwz3Km7sQZFTdB996iG';

/// Well-formed, but no such video: the player reports `videoNotFound`.
const missingVideoId = 'aaaaaaaaaaa';

/// Malformed: the player reports `invalidParam`.
const invalidVideoId = 'not-a-video';
