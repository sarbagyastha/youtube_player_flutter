// Copyright 2026 Sarbagya Dhaubanjar. All rights reserved.
// Use of this source code is governed by a BSD-3-Clause license that can be
// found in the LICENSE file.

#include <webkit2/webkit2.h>

#include <cstdint>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <unistd.h>
#include <utility>
#include <vector>

namespace {

struct PlayerState {
  GtkWidget* window = nullptr;
  WebKitWebView* web_view = nullptr;
  WebKitUserContentManager* content_manager = nullptr;
  std::string base_url;
  bool created = false;
};

PlayerState player;


struct JsonValue {
  enum class Type { kNull, kBool, kNumber, kString, kArray, kObject };

  Type type = Type::kNull;
  bool boolean = false;
  double number = 0;
  std::string string;
  std::vector<JsonValue> array;
  std::vector<std::pair<std::string, JsonValue>> object;

  const JsonValue* Get(const std::string& key) const {
    if (type != Type::kObject) return nullptr;
    for (const auto& entry : object) {
      if (entry.first == key) return &entry.second;
    }
    return nullptr;
  }
};

class JsonParser {
 public:
  explicit JsonParser(std::string_view text) : text_(text) {}

  bool Parse(JsonValue& output) {
    SkipWhitespace();
    if (!ParseValue(output)) return false;
    SkipWhitespace();
    return position_ == text_.size();
  }

 private:
  std::string_view text_;
  size_t position_ = 0;

  void SkipWhitespace() {
    while (position_ < text_.size()) {
      const char c = text_[position_];
      if (c != ' ' && c != '\t' && c != '\r' && c != '\n') break;
      position_++;
    }
  }

  bool Consume(char expected) {
    if (position_ >= text_.size() || text_[position_] != expected) return false;
    position_++;
    return true;
  }

  bool ConsumeLiteral(std::string_view literal) {
    if (text_.substr(position_, literal.size()) != literal) return false;
    position_ += literal.size();
    return true;
  }

  bool ParseValue(JsonValue& output) {
    SkipWhitespace();
    if (position_ >= text_.size()) return false;
    switch (text_[position_]) {
      case 'n':
        if (!ConsumeLiteral("null")) return false;
        output = JsonValue();
        return true;
      case 't':
        if (!ConsumeLiteral("true")) return false;
        output = JsonValue();
        output.type = JsonValue::Type::kBool;
        output.boolean = true;
        return true;
      case 'f':
        if (!ConsumeLiteral("false")) return false;
        output = JsonValue();
        output.type = JsonValue::Type::kBool;
        return true;
      case '"':
        output = JsonValue();
        output.type = JsonValue::Type::kString;
        return ParseString(output.string);
      case '[':
        return ParseArray(output);
      case '{':
        return ParseObject(output);
      default:
        return ParseNumber(output);
    }
  }

  bool ParseObject(JsonValue& output) {
    if (!Consume('{')) return false;
    output = JsonValue();
    output.type = JsonValue::Type::kObject;
    SkipWhitespace();
    if (Consume('}')) return true;
    while (position_ < text_.size()) {
      SkipWhitespace();
      std::string key;
      if (!ParseString(key)) return false;
      SkipWhitespace();
      if (!Consume(':')) return false;
      JsonValue value;
      if (!ParseValue(value)) return false;
      output.object.emplace_back(std::move(key), std::move(value));
      SkipWhitespace();
      if (Consume('}')) return true;
      if (!Consume(',')) return false;
    }
    return false;
  }

  bool ParseArray(JsonValue& output) {
    if (!Consume('[')) return false;
    output = JsonValue();
    output.type = JsonValue::Type::kArray;
    SkipWhitespace();
    if (Consume(']')) return true;
    while (position_ < text_.size()) {
      JsonValue value;
      if (!ParseValue(value)) return false;
      output.array.push_back(std::move(value));
      SkipWhitespace();
      if (Consume(']')) return true;
      if (!Consume(',')) return false;
    }
    return false;
  }

  static void AppendUtf8(std::string& output, uint32_t codepoint) {
    if (codepoint < 0x80) {
      output.push_back(static_cast<char>(codepoint));
    } else if (codepoint < 0x800) {
      output.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
      output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    } else if (codepoint < 0x10000) {
      output.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
      output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
      output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    } else {
      output.push_back(static_cast<char>(0xf0 | (codepoint >> 18)));
      output.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f)));
      output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
      output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    }
  }

  bool ParseHex(uint16_t& output) {
    if (position_ + 4 > text_.size()) return false;
    uint16_t value = 0;
    for (int i = 0; i < 4; i++) {
      const char c = text_[position_++];
      value <<= 4;
      if (c >= '0' && c <= '9') {
        value |= c - '0';
      } else if (c >= 'a' && c <= 'f') {
        value |= c - 'a' + 10;
      } else if (c >= 'A' && c <= 'F') {
        value |= c - 'A' + 10;
      } else {
        return false;
      }
    }
    output = value;
    return true;
  }

  bool ParseString(std::string& output) {
    if (!Consume('"')) return false;
    output.clear();
    while (position_ < text_.size()) {
      const unsigned char c = text_[position_++];
      if (c == '"') return true;
      if (c != '\\') {
        output.push_back(static_cast<char>(c));
        continue;
      }
      if (position_ >= text_.size()) return false;
      switch (text_[position_++]) {
        case '"': output.push_back('"'); break;
        case '\\': output.push_back('\\'); break;
        case '/': output.push_back('/'); break;
        case 'b': output.push_back('\b'); break;
        case 'f': output.push_back('\f'); break;
        case 'n': output.push_back('\n'); break;
        case 'r': output.push_back('\r'); break;
        case 't': output.push_back('\t'); break;
        case 'u': {
          uint16_t first = 0;
          if (!ParseHex(first)) return false;
          uint32_t codepoint = first;
          if (first >= 0xd800 && first <= 0xdbff) {
            if (position_ + 2 > text_.size() || text_[position_] != '\\' ||
                text_[position_ + 1] != 'u') {
              return false;
            }
            position_ += 2;
            uint16_t second = 0;
            if (!ParseHex(second) || second < 0xdc00 || second > 0xdfff) {
              return false;
            }
            codepoint = 0x10000 + ((first - 0xd800) << 10) + second - 0xdc00;
          } else if (first >= 0xdc00 && first <= 0xdfff) {
            return false;
          }
          AppendUtf8(output, codepoint);
          break;
        }
        default:
          return false;
      }
    }
    return false;
  }

  bool ParseNumber(JsonValue& output) {
    const size_t start = position_;
    if (position_ < text_.size() && text_[position_] == '-') position_++;
    if (position_ >= text_.size()) return false;
    if (text_[position_] == '0') {
      position_++;
    } else {
      if (text_[position_] < '1' || text_[position_] > '9') return false;
      while (position_ < text_.size() && text_[position_] >= '0' &&
             text_[position_] <= '9') {
        position_++;
      }
    }
    if (position_ < text_.size() && text_[position_] == '.') {
      position_++;
      if (position_ >= text_.size() || text_[position_] < '0' ||
          text_[position_] > '9') {
        return false;
      }
      while (position_ < text_.size() && text_[position_] >= '0' &&
             text_[position_] <= '9') {
        position_++;
      }
    }
    if (position_ < text_.size() &&
        (text_[position_] == 'e' || text_[position_] == 'E')) {
      position_++;
      if (position_ < text_.size() &&
          (text_[position_] == '+' || text_[position_] == '-')) {
        position_++;
      }
      if (position_ >= text_.size() || text_[position_] < '0' ||
          text_[position_] > '9') {
        return false;
      }
      while (position_ < text_.size() && text_[position_] >= '0' &&
             text_[position_] <= '9') {
        position_++;
      }
    }
    output = JsonValue();
    output.type = JsonValue::Type::kNumber;
    output.number = std::stod(std::string(text_.substr(start, position_ - start)));
    return true;
  }
};

std::string JsonQuote(const std::string& value) {
  std::ostringstream out;
  out << '"';
  for (const unsigned char c : value) {
    switch (c) {
      case '"':
        out << "\\\"";
        break;
      case '\\':
        out << "\\\\";
        break;
      case '\b':
        out << "\\b";
        break;
      case '\f':
        out << "\\f";
        break;
      case '\n':
        out << "\\n";
        break;
      case '\r':
        out << "\\r";
        break;
      case '\t':
        out << "\\t";
        break;
      default:
        if (c < 0x20) {
          out << "\\u" << std::hex << std::setw(4) << std::setfill('0')
              << static_cast<int>(c) << std::dec;
        } else {
          out << static_cast<char>(c);
        }
    }
  }
  out << '"';
  return out.str();
}

void SendLine(const std::string& line) {
  std::cout << line << '\n' << std::flush;
}

void SendSimple(const char* type) {
  std::ostringstream out;
  out << "{\"type\":" << JsonQuote(type) << '}';
  SendLine(out.str());
}

void SendMessage(const std::string& json) {
  SendLine("{\"type\":\"message\",\"json\":" + JsonQuote(json) + '}');
}

void SendNavigation(const std::string& url) {
  SendLine("{\"type\":\"navigation\",\"url\":" + JsonQuote(url) + '}');
}

void SendLoadError(const std::string& message, const std::string& url) {
  SendLine("{\"type\":\"loadError\",\"message\":" + JsonQuote(message) +
           ",\"url\":" + JsonQuote(url) + '}');
}

void SendFullscreen(bool fullscreen) {
  SendLine(std::string("{\"type\":\"fullscreen\",\"fullscreen\":") +
           (fullscreen ? "true" : "false") + '}');
}

void SendFatal(const std::string& message) {
  SendLine("{\"type\":\"fatal\",\"message\":" + JsonQuote(message) + '}');
}

std::string PropertyString(const JsonValue& object, const char* name) {
  const JsonValue* property = object.Get(name);
  return property && property->type == JsonValue::Type::kString
             ? property->string
             : std::string();
}

bool PropertyBool(const JsonValue& object, const char* name) {
  const JsonValue* property = object.Get(name);
  return property && property->type == JsonValue::Type::kBool &&
         property->boolean;
}

uint32_t PropertyInt(const JsonValue& object, const char* name) {
  const JsonValue* property = object.Get(name);
  return property && property->type == JsonValue::Type::kNumber
             ? static_cast<uint32_t>(property->number)
             : 0;
}

void ScriptMessageReceived(WebKitUserContentManager* manager,
                           WebKitJavascriptResult* result, gpointer user_data) {
  JSCValue* value = webkit_javascript_result_get_js_value(result);
  if (!value || !jsc_value_is_string(value)) return;
  gchar* text = jsc_value_to_string(value);
  if (text) {
    SendMessage(text);
    g_free(text);
  }
}

void JavaScriptFinished(GObject* object, GAsyncResult* result,
                        gpointer user_data) {
  GError* error = nullptr;
  JSCValue* value = webkit_web_view_evaluate_javascript_finish(
      WEBKIT_WEB_VIEW(object), result, &error);
  if (value) g_object_unref(value);
  if (error) g_error_free(error);
}

void EvaluateJavaScript(const std::string& script) {
  if (!player.web_view) return;
  webkit_web_view_evaluate_javascript(player.web_view, script.c_str(), -1,
                                      nullptr, nullptr, nullptr,
                                      JavaScriptFinished, nullptr);
}

void ReceiveInPage(const std::string& json) {
  EvaluateJavaScript("window.__yp&&window.__yp.recv(" + JsonQuote(json) + ")");
}

GdkRGBA ColorFromArgb(uint32_t color) {
  return GdkRGBA{
      static_cast<gdouble>((color >> 16) & 0xff) / 255.0,
      static_cast<gdouble>((color >> 8) & 0xff) / 255.0,
      static_cast<gdouble>(color & 0xff) / 255.0,
      static_cast<gdouble>((color >> 24) & 0xff) / 255.0,
  };
}

gboolean EnterFullscreen(WebKitWebView* web_view, gpointer user_data) {
  SendFullscreen(true);
  return FALSE;
}

gboolean LeaveFullscreen(WebKitWebView* web_view, gpointer user_data) {
  SendFullscreen(false);
  return FALSE;
}

bool AllowedNavigation(const std::string& url) {
  if (url == player.base_url || url == "about:blank" ||
      url == "about:srcdoc") {
    return true;
  }
  const std::string youtube = "https://www.youtube.com/";
  const std::string nocookie = "https://www.youtube-nocookie.com/";
  for (const std::string& host : {youtube, nocookie}) {
    if (url.rfind(host, 0) != 0) continue;
    const std::string path = url.substr(host.size());
    if (path.rfind("embed/", 0) == 0 || path.rfind("iframe_api", 0) == 0 ||
        path.rfind("generate_204", 0) == 0) {
      return true;
    }
  }
  return false;
}

gboolean DecidePolicy(WebKitWebView* web_view, WebKitPolicyDecision* decision,
                      WebKitPolicyDecisionType type, gpointer user_data) {
  if (type != WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION) return FALSE;
  WebKitNavigationPolicyDecision* navigation_decision =
      WEBKIT_NAVIGATION_POLICY_DECISION(decision);
  WebKitNavigationAction* action =
      webkit_navigation_policy_decision_get_navigation_action(
          navigation_decision);
  WebKitURIRequest* request = webkit_navigation_action_get_request(action);
  const gchar* uri = request ? webkit_uri_request_get_uri(request) : nullptr;
  if (!uri) return FALSE;
  const std::string url = uri;
  if (AllowedNavigation(url)) return FALSE;
  webkit_policy_decision_ignore(decision);
  SendNavigation(url);
  return TRUE;
}

GtkWidget* CreateWebView(WebKitWebView* web_view,
                         WebKitNavigationAction* action, gpointer user_data) {
  WebKitURIRequest* request = webkit_navigation_action_get_request(action);
  const gchar* uri = request ? webkit_uri_request_get_uri(request) : nullptr;
  if (uri) SendNavigation(uri);
  return nullptr;
}

gboolean LoadFailed(WebKitWebView* web_view, WebKitLoadEvent load_event,
                    gchar* uri, GError* error, gpointer user_data) {
  SendLoadError(error && error->message ? error->message : "Load failed.",
                uri ? uri : "");
  return TRUE;
}

void WebProcessTerminated(WebKitWebView* web_view,
                          WebKitWebProcessTerminationReason reason,
                          gpointer user_data) {
  SendFatal("The WebKit web process terminated.");
}

void CreatePlayer(const JsonValue& config) {
  if (player.created) return;
  player.created = true;
  player.base_url = PropertyString(config, "baseUrl");
  const std::string html = PropertyString(config, "html");
  const std::string frame_script = PropertyString(config, "frameScript");
  const std::string user_agent = PropertyString(config, "userAgent");

  player.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_decorated(GTK_WINDOW(player.window), FALSE);
  gtk_window_set_default_size(GTK_WINDOW(player.window), 640, 360);
  gtk_window_set_resizable(GTK_WINDOW(player.window), TRUE);

  player.content_manager = webkit_user_content_manager_new();
  g_signal_connect(player.content_manager,
                   "script-message-received::ypBridge",
                   G_CALLBACK(ScriptMessageReceived), nullptr);
  webkit_user_content_manager_register_script_message_handler(
      player.content_manager, "ypBridge");

  if (!frame_script.empty()) {
    WebKitUserScript* script = webkit_user_script_new(
        frame_script.c_str(), WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
        WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START, nullptr, nullptr);
    webkit_user_content_manager_add_script(player.content_manager, script);
    webkit_user_script_unref(script);
  }

  player.web_view = WEBKIT_WEB_VIEW(
      webkit_web_view_new_with_user_content_manager(player.content_manager));
  WebKitSettings* settings = webkit_settings_new();
  webkit_settings_set_media_playback_requires_user_gesture(settings, FALSE);
  webkit_settings_set_media_playback_allows_inline(settings, TRUE);
  webkit_settings_set_enable_fullscreen(settings, TRUE);
  webkit_settings_set_enable_developer_extras(
      settings, PropertyBool(config, "debug"));
  if (!user_agent.empty()) {
    webkit_settings_set_user_agent(settings, user_agent.c_str());
  }
  webkit_web_view_set_settings(player.web_view, settings);
  g_object_unref(settings);

  const GdkRGBA background = ColorFromArgb(PropertyInt(config, "backgroundColor"));
  webkit_web_view_set_background_color(player.web_view, &background);

  g_signal_connect(player.web_view, "decide-policy", G_CALLBACK(DecidePolicy),
                   nullptr);
  g_signal_connect(player.web_view, "create", G_CALLBACK(CreateWebView),
                   nullptr);
  g_signal_connect(player.web_view, "load-failed", G_CALLBACK(LoadFailed),
                   nullptr);
  g_signal_connect(player.web_view, "web-process-terminated",
                   G_CALLBACK(WebProcessTerminated), nullptr);
  g_signal_connect(player.web_view, "enter-fullscreen",
                   G_CALLBACK(EnterFullscreen), nullptr);
  g_signal_connect(player.web_view, "leave-fullscreen",
                   G_CALLBACK(LeaveFullscreen), nullptr);

  gtk_container_add(GTK_CONTAINER(player.window), GTK_WIDGET(player.web_view));
  gtk_widget_show_all(player.window);
  webkit_web_view_load_html(player.web_view, html.c_str(),
                            player.base_url.c_str());
  SendSimple("ready");
}

void ExitFullscreen() {
  EvaluateJavaScript(
      "document.exitFullscreen?document.exitFullscreen():"
      "document.webkitExitFullscreen&&document.webkitExitFullscreen()");
}

void HandleCommand(const JsonValue& command) {
  const std::string type = PropertyString(command, "type");
  if (type == "create") {
    CreatePlayer(command);
  } else if (type == "evaluate") {
    ReceiveInPage(PropertyString(command, "json"));
  } else if (type == "backgroundColor") {
    if (!player.web_view) return;
    const GdkRGBA color = ColorFromArgb(PropertyInt(command, "color"));
    webkit_web_view_set_background_color(player.web_view, &color);
  } else if (type == "exitFullscreen") {
    ExitFullscreen();
  }
}

gboolean StdinReady(GIOChannel* channel, GIOCondition condition,
                    gpointer user_data) {
  while (condition & G_IO_IN) {
    gchar* line = nullptr;
    gsize length = 0;
    GError* error = nullptr;
    const GIOStatus status =
        g_io_channel_read_line(channel, &line, &length, nullptr, &error);
    if (error) {
      SendFatal(error->message);
      g_error_free(error);
      gtk_main_quit();
      return G_SOURCE_REMOVE;
    }
    if (status == G_IO_STATUS_NORMAL && line) {
      std::string text(line, length);
      g_free(line);
      JsonValue command;
      if (JsonParser(text).Parse(command) &&
          command.type == JsonValue::Type::kObject) {
        HandleCommand(command);
      }
      return G_SOURCE_CONTINUE;
    }
    if (line) g_free(line);
    break;
  }
  if (condition & (G_IO_HUP | G_IO_ERR | G_IO_NVAL)) {
    gtk_main_quit();
    return G_SOURCE_REMOVE;
  }
  return G_SOURCE_CONTINUE;
}

}  // namespace

int main(int argc, char** argv) {
  gtk_init(&argc, &argv);
  GIOChannel* input = g_io_channel_unix_new(STDIN_FILENO);
  g_io_channel_set_encoding(input, nullptr, nullptr);
  g_io_add_watch(input,
                 static_cast<GIOCondition>(G_IO_IN | G_IO_HUP | G_IO_ERR |
                                           G_IO_NVAL),
                 StdinReady, nullptr);
  g_io_channel_unref(input);
  gtk_main();
  return 0;
}
