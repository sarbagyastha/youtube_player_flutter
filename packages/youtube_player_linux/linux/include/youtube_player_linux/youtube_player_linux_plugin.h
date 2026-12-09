#ifndef FLUTTER_PLUGIN_YOUTUBE_PLAYER_LINUX_PLUGIN_H_
#define FLUTTER_PLUGIN_YOUTUBE_PLAYER_LINUX_PLUGIN_H_

#include <flutter_linux/flutter_linux.h>

G_BEGIN_DECLS

#ifdef FLUTTER_PLUGIN_IMPL
#define FLUTTER_PLUGIN_EXPORT __attribute__((visibility("default")))
#else
#define FLUTTER_PLUGIN_EXPORT
#endif

G_DECLARE_FINAL_TYPE(YoutubePlayerLinuxPlugin, youtube_player_linux_plugin,
                     YOUTUBE_PLAYER, LINUX_PLUGIN, GObject)

FLUTTER_PLUGIN_EXPORT void youtube_player_linux_plugin_register_with_registrar(
    FlPluginRegistrar* registrar);

G_END_DECLS

#endif
