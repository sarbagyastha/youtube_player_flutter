// Copyright 2026 Sarbagya Dhaubanjar. All rights reserved.
// Use of this source code is governed by a BSD-3-Clause license that can be
// found in the LICENSE file.

#include "include/youtube_player_linux/youtube_player_linux_plugin.h"

#include <gtk/gtk.h>

#include <cstring>
#include <set>
#include <string>

#define YOUTUBE_PLAYER_LINUX_PLUGIN(obj)                                     \
  (G_TYPE_CHECK_INSTANCE_CAST((obj), youtube_player_linux_plugin_get_type(), \
                              YoutubePlayerLinuxPlugin))

struct _YoutubePlayerLinuxPlugin {
  GObject parent_instance;
  FlPluginRegistrar* registrar;
  FlMethodChannel* channel;
  std::set<std::string>* fullscreen_clients;
  bool window_was_fullscreen;
};

G_DEFINE_TYPE(YoutubePlayerLinuxPlugin, youtube_player_linux_plugin,
              g_object_get_type())

static GtkWindow* get_window(YoutubePlayerLinuxPlugin* self) {
  FlView* view = fl_plugin_registrar_get_view(self->registrar);
  if (view == nullptr) return nullptr;
  GtkWidget* toplevel = gtk_widget_get_toplevel(GTK_WIDGET(view));
  return GTK_IS_WINDOW(toplevel) ? GTK_WINDOW(toplevel) : nullptr;
}

static bool window_is_fullscreen(GtkWindow* window) {
  GdkWindow* gdk_window = gtk_widget_get_window(GTK_WIDGET(window));
  return gdk_window != nullptr &&
         (gdk_window_get_state(gdk_window) & GDK_WINDOW_STATE_FULLSCREEN) != 0;
}

static FlMethodResponse* set_window_fullscreen(YoutubePlayerLinuxPlugin* self,
                                               FlValue* args) {
  if (args == nullptr || fl_value_get_type(args) != FL_VALUE_TYPE_MAP) {
    return FL_METHOD_RESPONSE(fl_method_error_response_new(
        "invalid_args", "setWindowFullscreen expects a map.", nullptr));
  }
  FlValue* fullscreen_value = fl_value_lookup_string(args, "fullscreen");
  FlValue* token_value = fl_value_lookup_string(args, "token");
  if (fullscreen_value == nullptr ||
      fl_value_get_type(fullscreen_value) != FL_VALUE_TYPE_BOOL ||
      token_value == nullptr ||
      fl_value_get_type(token_value) != FL_VALUE_TYPE_STRING) {
    return FL_METHOD_RESPONSE(fl_method_error_response_new(
        "invalid_args", "setWindowFullscreen expects token and fullscreen.", nullptr));
  }
  GtkWindow* window = get_window(self);
  if (window == nullptr) {
    return FL_METHOD_RESPONSE(fl_method_error_response_new(
        "window_unavailable", "The Flutter window is not available.", nullptr));
  }
  const bool fullscreen = fl_value_get_bool(fullscreen_value);
  const std::string token = fl_value_get_string(token_value);
  if (fullscreen) {
    const bool first_client = self->fullscreen_clients->empty();
    if (first_client) self->window_was_fullscreen = window_is_fullscreen(window);
    self->fullscreen_clients->insert(token);
    if (first_client && !self->window_was_fullscreen) {
      gtk_window_fullscreen(window);
    }
  } else {
    const bool removed = self->fullscreen_clients->erase(token) > 0;
    if (removed && self->fullscreen_clients->empty() &&
        !self->window_was_fullscreen) {
      gtk_window_unfullscreen(window);
    }
  }
  g_autoptr(FlValue) result = fl_value_new_bool(true);
  return FL_METHOD_RESPONSE(fl_method_success_response_new(result));
}

static void method_call_cb(FlMethodChannel* channel, FlMethodCall* method_call,
                           gpointer user_data) {
  YoutubePlayerLinuxPlugin* self = YOUTUBE_PLAYER_LINUX_PLUGIN(user_data);
  const gchar* method = fl_method_call_get_name(method_call);
  g_autoptr(FlMethodResponse) response = nullptr;
  if (std::strcmp(method, "setWindowFullscreen") == 0) {
    response = set_window_fullscreen(self, fl_method_call_get_args(method_call));
  } else {
    response = FL_METHOD_RESPONSE(fl_method_not_implemented_response_new());
  }
  fl_method_call_respond(method_call, response, nullptr);
}

static void youtube_player_linux_plugin_dispose(GObject* object) {
  YoutubePlayerLinuxPlugin* self = YOUTUBE_PLAYER_LINUX_PLUGIN(object);
  delete self->fullscreen_clients;
  self->fullscreen_clients = nullptr;
  g_clear_object(&self->channel);
  g_clear_object(&self->registrar);
  G_OBJECT_CLASS(youtube_player_linux_plugin_parent_class)->dispose(object);
}

static void youtube_player_linux_plugin_class_init(
    YoutubePlayerLinuxPluginClass* klass) {
  G_OBJECT_CLASS(klass)->dispose = youtube_player_linux_plugin_dispose;
}

static void youtube_player_linux_plugin_init(YoutubePlayerLinuxPlugin* self) {
  self->fullscreen_clients = new std::set<std::string>();
  self->window_was_fullscreen = false;
}

void youtube_player_linux_plugin_register_with_registrar(
    FlPluginRegistrar* registrar) {
  YoutubePlayerLinuxPlugin* plugin = YOUTUBE_PLAYER_LINUX_PLUGIN(
      g_object_new(youtube_player_linux_plugin_get_type(), nullptr));
  plugin->registrar = FL_PLUGIN_REGISTRAR(g_object_ref(registrar));

  g_autoptr(FlStandardMethodCodec) codec = fl_standard_method_codec_new();
  plugin->channel = fl_method_channel_new(
      fl_plugin_registrar_get_messenger(registrar), "youtube_player_linux",
      FL_METHOD_CODEC(codec));
  fl_method_channel_set_method_call_handler(plugin->channel, method_call_cb,
                                            g_object_ref(plugin),
                                            g_object_unref);

  g_object_unref(plugin);
}
